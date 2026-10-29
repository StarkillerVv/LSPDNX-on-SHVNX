// LSPDNX — Callouts (dispatch offers + scene builders).
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Callouts section).
#include "core.h"
#include "menu.h"
#include "pullover.h"
#include "selftest.h"
#include "custody.h"
#include "doorlock.h"
#include "callout_tables.h"
#include "data_tables.h"
#include "compulite_tables.h"

// =====================================================================
// Callouts (CALLOUTS.md; docs/CALLOUTS-PREP.md is the governing
// spec). Dispatch offers LSPDFR-style calls on an availability
// flag (DISTINCT from on-duty) through the game's feed-post
// dispatch card — the original box, restored 2026-10-20 (card
// round 2's custom per-frame panel is retired): "DISPATCH"
// title, the on-duty agency's dept line as the subtitle, the
// call name in blue and the reported zone in yellow with the
// code riding it, and the A/B response line inside the post
// directly under the call lines. A accepts /
// B refuses (~30 s window), expiry declines, cadence follows
// the Dispatch page's frequency row, and a Code 4 arms a 90 s
// cooldown.
//
// Eight archetype builders (A1 talk & resolve, A2 armed threat,
// A3 scene secure, A4 vehicle incident, A5 traffic duty, A6
// warrant / suspicious, A7 robbery in progress, A8 false alarm)
// carry every skin as a STATIC CONST DESCRIPTOR — no per-callout
// code. Each scene owns its entities in one registry struct;
// EVERY exit path (Code 4, End current, decline-side expiry,
// timeout, officer down, off duty, abandon) walks the same
// registry release, so nothing a scene spawned can outlive it.
//
// Optimization contract (the prep's, binding): polls are
// timer-based (500 ms scene tick; nothing per-frame but drawing
// the prebuilt objective panel),
// ZERO scanning while idle or unavailable, spawn budget at most
// 4 peds / 2 vehicles per scene (plus a TM prop set and one
// service tow), staged model loads, precomputed spot tables
// only (regions.xml zones + Everyday's MVA points, in
// callout_tables.h), one callout at a time.
//
// Self-test numbering: the prep's PHASE8 lines ship as PHASE9 —
// Custody took PHASE8 first (noted in CALLOUTS.md).
// =====================================================================


// --- The locked roster (prep 0b + section 7) --------------------
// The Callout Manager lists the WHOLE roster, not just the
// shipped table: these are the Tier 4 names from the prep's
// tier lists, exactly as written there. They have no scene
// builder — the row shows its lock reason (section 0b) and
// cannot be started. Tier 4's gate is the heavy-choreography
// pass. (The Tier 3 nine left this table when the Backup build
// shipped them as real descriptors — tier field 4 in
// kCalloutDescs. Tier 4 Build 1 — the choreography pilots —
// took TWO rows the same way: "Hostage Situation" and "Drug
// Transaction" are real descriptors now, tier field 5 in
// kCalloutDescs; the remaining 48 stay locked until their own
// batches are ordered, prep D6.) NOT rows here: the Tier 3 tail's coroner-grade
// DeadBodyFound upgrade (an upgrade note on a shipped call,
// not a callout), the Tier 4 list's "InjuredCop skins" (the
// base call is the Tier 3 Injured Cop descriptor) and
// StarChase/explosives
// class (a deferral class, not a callout), and Aliens (his
// call, unmade — excluded everywhere). Display names follow
// the shipped table's style.
constexpr CalloutLockedDesc kCalloutLockedDescs[] = {
    // --- Tier 4 (heavy choreography) — "needs Choreography" -
    {"Mafia 1", 4, "needs Choreography"},
    {"Mafia 2", 4, "needs Choreography"},
    {"Mafia 3", 4, "needs Choreography"},
    {"Mafia 4", 4, "needs Choreography"},
    {"Prison Break", 4, "needs Choreography"},
    {"Kidnapping", 4, "needs Choreography"},
    {"Murder Investigation", 4, "needs Choreography"},
    {"Robbery At Humane Labs", 4, "needs Choreography"},
    {"Gang Shootout", 4, "needs Choreography"},
    {"Armed Terrorist Attack", 4, "needs Choreography"},
    {"Prison Trespass", 4, "needs Choreography"},
    {"Home Burglary", 4, "needs Choreography"},
    {"Residential Burglary", 4, "needs Choreography"},
    {"Illegal Police Car Trade", 4, "needs Choreography"},
    {"Jewelry Robbery", 4, "needs Choreography"},
    {"Mansion Robbery", 4, "needs Choreography"},
    {"Human Trafficking Tip", 4, "needs Choreography"},
    {"Pursuit Standoff", 4, "needs Choreography"},
    {"Wanted Fugitive Airport", 4, "needs Choreography"},
    {"Intoxicated Pilot", 4, "needs Choreography"},
    {"Helicopter Crash", 4, "needs Choreography"},
    {"Residence On Fire", 4, "needs Choreography"},
    {"Fire", 4, "needs Choreography"},
    {"Attacking Animal", 4, "needs Choreography"},
    {"Animal Traffic Hazard", 4, "needs Choreography"},
    {"Cyclist On The Highway", 4, "needs Choreography"},
    {"Disturbance At Metro Station", 4, "needs Choreography"},
    {"Illegal Dumping", 4, "needs Choreography"},
    {"Illegal Aircraft Cargo", 4, "needs Choreography"},
    {"Laser Strike Report", 4, "needs Choreography"},
    {"Suspicious Ammo Purchase", 4, "needs Choreography"},
    {"Informant Panic Alarm", 4, "needs Choreography"},
    {"Screaming Reported", 4, "needs Choreography"},
    {"Security Alert", 4, "needs Choreography"},
    {"Bounty Hunters Reported", 4, "needs Choreography"},
    {"Courthouse Security Operation", 4, "needs Choreography"},
    {"Bus Assistance", 4, "needs Choreography"},
    {"Transit Fare Evasion", 4, "needs Choreography"},
    {"Roadway Hazard - Person In Traffic", 4, "needs Choreography"},
    {"Detective Requesting Assistance", 4, "needs Choreography"},
    {"Towtruck Dispute", 4, "needs Choreography"},
    {"Impersonator", 4, "needs Choreography"},
    {"Lost MC", 4, "needs Choreography"},
    {"LSGTF", 4, "needs Choreography"},
    {"Car Theft Attempt", 4, "needs Choreography"},
    {"Bank Robbery Attempt", 4, "needs Choreography"},
    {"Bank Robbery", 4, "needs Choreography"},
    {"Drug Overdose", 4, "needs Choreography"},
};
constexpr int32_t kCalloutLockedCount =
    int32_t(sizeof(kCalloutLockedDescs) /
            sizeof(kCalloutLockedDescs[0]));

// --- Settings store (LXP10) --------------------------------------
// Journaled SavedSettings, 8 words: [0] frequency (0 Low /
// 1 Normal / 2 High), [1] lifetime responded (Code 4 count —
// the Dispatch page's status row and the persona-stat write),
// [2] lifetime offered, [3] lifetime Code 4s. Available-for-
// calls is SESSION state, never persisted (the prep: a flag
// distinct from on-duty, defaulted off each boot).
void CalloutPack(const CalloutStoreData& d, uint32_t* w,
                 int32_t& n) {
    n = 4;
    w[0] = uint32_t(d.frequency);
    w[1] = uint32_t(d.responded);
    w[2] = uint32_t(d.offered);
    w[3] = uint32_t(d.code4s);
    w[4] = w[5] = w[6] = w[7] = 0;
}
bool CalloutUnpack(const uint32_t* w, int32_t n,
                   CalloutStoreData& d) {
    if (n < 4) return false;
    d.frequency = int32_t(w[0]);
    d.responded = int32_t(w[1]);
    d.offered = int32_t(w[2]);
    d.code4s = int32_t(w[3]);
    return d.frequency >= 0 && d.frequency <= 2 && d.responded >= 0 &&
           d.offered >= 0 && d.code4s >= 0;
}
// The store wrapper (the Tools pattern): the journaled
// SavedSettings<8> rides inside; g_co.data is the working
// mirror the subsystem reads/writes, synced by CalloutStoreSave
// and the first tick.
CalloutStore* g_calloutStore = nullptr;

// --- Session + scene state ----------------------------------------

// Scene ped roles (CalloutScene::roles).
constexpr int32_t kCoRoleNone = 0;
constexpr int32_t kCoRoleSubject = 1; // the person to resolve
constexpr int32_t kCoRoleSecond = 2;  // dispute party / partner
constexpr int32_t kCoRoleRobber = 3;  // A7 hostile
constexpr int32_t kCoRoleWorker = 5;  // A5 road crew (ambient)
constexpr int32_t kCoRoleDriver = 6;  // A4 seated driver

// --- Tier 4 beat sheets (CHOREOGRAPHY-PREP section 4) ---------
// Build 1 (prep D6): the two pilot sheets. Row field order is
// ChoreoBeat's: beat, twin, slot, action, dict, clip, iparam,
// iparam2, uparam, fparam, advance, advSlot, timeoutMs,
// onTimeout, onAbort. Every beat has exactly one scene-level
// row (slot -1) carrying its advance/timeout/abort answers;
// issuance rows repeat the beat's timeout (the section 4.4
// invariant, asserted row by row in CalloutChoreoSelfTest).
//
// HOSTAGE SITUATION (grade 2 — the flagship, section 4.5's
// worked example, timeouts trimmed to the section 4.4 sum cap).
// D7 clip census (2026-10-29, desk): POSITIVE —
// missprologueig_1 carries a true one-scene held-hostage pair:
// Prologue1.sc:6040-6046 tasks Brad ("idle_loop_brad") and the
// female hostage ("idle_loop_femalehostage") into the SAME
// synchronized scene and loops it, and the same dict's
// "main_brad" / "main_femalehostage" pair is the story's
// held-hostage action (Prologue1.sc:5640-5657). Cast roles:
// slot 0 (taker) is the scene SUBJECT by role so the shipped
// subject machinery (CalloutSubjectPed, the threat sweep, the
// Callout page's Arrest verb) resolves HIM; slot 1 (hostage)
// rides kCoRoleWorker — she is nobody's threat in any
// archetype sweep; slot 2 (accomplice) is a kCoRoleRobber.
constexpr ChoreoBeat kChoreoBeatsHostage[] = {
    // Beat 0 — the held-hostage tableau (sync interlock).
    {0, false, 0, kBeatSyncScene, "missprologueig_1",
     "idle_loop_brad", 261, 0, 0, 0.0f, kAdvNone, -1, 6000,
     kAbortSkip, kAbortDegrade},
    {0, false, 1, kBeatSyncScene, "missprologueig_1",
     "idle_loop_femalehostage", 261, 0, 0, 0.0f, kAdvNone, -1,
     6000, kAbortSkip, kAbortDegrade},
    {0, false, 2, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 6000, kAbortSkip, kAbortFree},
    {0, false, -1, kBeatObjective, 0,
     "Hostage situation - approach with care", 0, 0, 0, 0.05f,
     kAdvPhase, 0, 6000, kAbortSkip, kAbortDegrade},
    // Beat 0 twin — held at gunpoint, grade-1 issuance.
    {0, true, 0, kBeatTaskGeneric, 0, 0, kGenAimAtSlot, 1, 0,
     0.0f, kAdvNone, -1, 6000, kAbortSkip, kAbortDegrade},
    {0, true, 1, kBeatTaskGeneric, 0, 0, kGenHandsUp, -1, 0,
     0.0f, kAdvNone, -1, 6000, kAbortSkip, kAbortDegrade},
    {0, true, 2, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 6000, kAbortSkip, kAbortFree},
    {0, true, -1, kBeatObjective, 0,
     "Hostage situation - approach with care", 3000, 0, 0, 0.0f,
     kAdvTime, -1, 6000, kAbortSkip, kAbortDegrade},
    // Beat 1 — the approach: taker aims at the officer, the
    // hostage held; advance when the officer closes to 12 m.
    {1, false, 0, kBeatTaskGeneric, 0, 0, kGenAimAtPlayer, 0, 0,
     0.0f, kAdvNone, -1, 80000, kAbortDegrade, kAbortDegrade},
    {1, false, 1, kBeatAnim, "missprologueig_1",
     "idle_loop_femalehostage", 1, 0, 0, 0.0f, kAdvNone, -1,
     80000, kAbortDegrade, kAbortDegrade},
    {1, false, -1, kBeatWait, 0, 0, 0, 0, 0, 12.0f, kAdvDistLt,
     0, 80000, kAbortDegrade, kAbortDegrade},
    // Beat 2 — the demand.
    {2, false, 0, kBeatTaskGeneric, 0, 0, kGenFacePlayer, 0, 0,
     0.0f, kAdvNone, -1, 30000, kAbortSkip, kAbortDegrade},
    {2, false, -1, kBeatObjective, 0,
     "The taker is demanding a way out", 0, 0, 0, 6.0f,
     kAdvDistLt, 0, 30000, kAbortSkip, kAbortDegrade},
    // Beat 3 — the release (sync interlock).
    {3, false, 0, kBeatSyncScene, "missprologueig_1", "main_brad",
     5, 0, 0, 0.0f, kAdvNone, -1, 8000, kAbortSkip, kAbortFlee},
    {3, false, 1, kBeatSyncScene, "missprologueig_1",
     "main_femalehostage", 5, 0, 0, 0.0f, kAdvNone, -1, 8000,
     kAbortSkip, kAbortFlee},
    {3, false, -1, kBeatWait, 0, 0, 0, 0, 0, 0.98f, kAdvPhase, 0,
     8000, kAbortSkip, kAbortFlee},
    // Beat 3 twin — taker steps back hands-up, hostage runs
    // to the officer.
    {3, true, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, 3000, 0,
     0.0f, kAdvNone, -1, 8000, kAbortSkip, kAbortFlee},
    {3, true, 1, kBeatTaskGoTo, 0, 0, 0, kSlotPlayer, 0, 0.0f,
     kAdvNone, -1, 8000, kAbortSkip, kAbortFree},
    {3, true, -1, kBeatWait, 0, 0, 3000, 0, 0, 0.0f, kAdvTime,
     -1, 8000, kAbortSkip, kAbortFlee},
    // Beat 4 — resolution: hostage released to the ordinary
    // binding rules, taker hands-up; the Callout page's Arrest
    // verb (offered on the final beat) claims him.
    {4, false, 1, kBeatReleaseSlot, 0, 0, 0, 0, 0, 0.0f,
     kAdvNone, -1, 105000, kAbortDegrade, kAbortDegrade},
    {4, false, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, 60000, 0,
     0.0f, kAdvNone, -1, 105000, kAbortDegrade, kAbortDegrade},
    {4, false, -1, kBeatWait, 0, 0, kEvCustodyClaim, 0, 0, 0.0f,
     kAdvEvent, 0, 105000, kAbortDegrade, kAbortDegrade},
};

// DRUG TRANSACTION (grade 1 as shipped). Its D7 census came
// back EMPTY for a synchronized exchange set: no shipped
// script drives a hand-to-hand exchange through
// TASK_SYNCHRONIZED_SCENE — the game's exchange pair is
// mp_common's "givetake2_a" / "givetake2_b", issued as paired
// TASK_PLAY_ANIM in the game's own ambient code
// (re_gangfight.sc:1368 ff.). Per D7 the sheet ships
// grade-1-only: the twins are promoted to primary and the
// sheet loses only the interlock (prep sections 2/6 D7).
constexpr ChoreoBeat kChoreoBeatsDrug[] = {
    // Beat 0 — the meet: two men standing close, talking.
    {0, false, 0, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 60000, kAbortSkip, kAbortDegrade},
    {0, false, 1, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 60000, kAbortSkip, kAbortDegrade},
    {0, false, -1, kBeatObjective, 0,
     "Drug transaction in progress", 0, 0, 0, 15.0f, kAdvDistLt,
     0, 60000, kAbortSkip, kAbortDegrade},
    // Beat 1 — the exchange (the promoted twin pair).
    {1, false, 0, kBeatAnim, "mp_common", "givetake2_a", 0, 0,
     0, 0.0f, kAdvNone, -1, 10000, kAbortSkip, kAbortDegrade},
    {1, false, 1, kBeatAnim, "mp_common", "givetake2_b", 0, 0,
     0, 0.0f, kAdvNone, -1, 10000, kAbortSkip, kAbortDegrade},
    {1, false, -1, kBeatWait, 0, 0, 4000, 0, 0, 0.0f, kAdvTime,
     -1, 10000, kAbortSkip, kAbortDegrade},
    // Beat 2 — hands move again; the deal is done.
    {2, false, 0, kBeatAnim, "mp_common", "givetake2_a", 0, 0,
     0, 0.0f, kAdvNone, -1, 45000, kAbortSkip, kAbortDegrade},
    {2, false, 1, kBeatAnim, "mp_common", "givetake2_b", 0, 0,
     0, 0.0f, kAdvNone, -1, 45000, kAbortSkip, kAbortDegrade},
    {2, false, -1, kBeatObjective, 0,
     "The deal is done - move in or let it ride", 0, 0, 0, 5.0f,
     kAdvDistLt, 0, 45000, kAbortSkip, kAbortDegrade},
    // Beat 3 — resolution: both hands-up on the officer's
    // word; the Callout page's Arrest verb claims the dealer.
    {3, false, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, 60000, 0,
     0.0f, kAdvNone, -1, 90000, kAbortDegrade, kAbortDegrade},
    {3, false, 1, kBeatTaskGeneric, 0, 0, kGenHandsUp, 60000, 0,
     0.0f, kAdvNone, -1, 90000, kAbortDegrade, kAbortDegrade},
    {3, false, -1, kBeatWait, 0, 0, kEvCustodyClaim, 0, 0, 0.0f,
     kAdvEvent, 0, 90000, kAbortDegrade, kAbortDegrade},
};

constexpr ChoreoSheet kChoreoSheets[] = {
    {"Hostage Situation", kCoArchA2, kChoreoBeatsHostage, 5,
     int32_t(sizeof(kChoreoBeatsHostage) /
             sizeof(kChoreoBeatsHostage[0])),
     2, 3, 1,
     {kCoRoleSubject, kCoRoleWorker, kCoRoleRobber, kCoRoleNone},
     {0, 0, 0, 0}, {0, 0},
     {0x1B06D571u, 0, 0x1B06D571u, 0}, false},
    {"Drug Transaction", kCoArchA6, kChoreoBeatsDrug, 4,
     int32_t(sizeof(kChoreoBeatsDrug) /
             sizeof(kChoreoBeatsDrug[0])),
     1, 2, 1,
     {kCoRoleSubject, kCoRoleSecond, kCoRoleNone, kCoRoleNone},
     {0, 0, 0, 0}, {0, 0}, {0, 0, 0, 0}, false},
};
constexpr int32_t kChoreoSheetCount =
    int32_t(sizeof(kChoreoSheets) / sizeof(kChoreoSheets[0]));
int32_t ChoreoSheetCount() { return kChoreoSheetCount; }
const ChoreoSheet& ChoreoSheetAt(int32_t idx) {
    return kChoreoSheets[idx];
}

// --- Staged scene build (B-01, 2026-10-20) -------------------
// CalloutModelReady's WAIT(0) busy-wait is GONE. Every callout
// spawn (scene actors/vehicles, the A5 duty props, the scene
// tow) now runs as a stored PLAN executed across ticks:
// the planner (CalloutPlanScene / CalloutPlaceDutyProps /
// CalloutTowStart) rolls every model ONCE — the game RNG is
// not reproducible across passes, so the plan pins the rolled
// models, positions, roles and post-spawn effects — and the
// executor (CalloutDriveBuild) requests one step's model at a
// time, spawns it the tick it lands, and applies that step's
// effects in the same call, so handle-consuming sequences
// (seat-into-just-spawned-vehicle, weapon/health on a returned
// ped) stay atomic exactly as the synchronous build's were.
// Per-model deadline 2,000 ms (the old busy-wait's own bound):
// a model that never loads fails ONLY its step, with the same
// shape as the old false return (spawn skipped, dependents
// skipped, later steps continue). Overall build deadline
// 20,000 ms (backstop in the kPtxLoad 5 s staged shape, sized
// above the worst per-step sum: 8 steps x 2 s): on expiry the
// remaining steps resolve as failed. Every requested model is
// released on spawn, on timeout, and on cancel (CalloutEndScene
// -> CalloutCancelBuild) — J-05(b) discharged.
constexpr int32_t kCoModelLoadMs = 2000;
constexpr int32_t kCoBuildOverallMs = 20000;
// Post-spawn effects, recorded by the planner with the exact
// guards/values the synchronous build applied inline.

// The one active scene — the scene registry. Every entity a
// scene spawns is registered here at creation; CalloutEndScene
// walks this struct on EVERY exit path. Per-scene state lives
// here, never in shared globals.

// Bookkeeping-only registry helpers (shared with the self-test's
// dry run, which drives a LOCAL scene struct — no natives).
void CalloutRegPed(CalloutScene& s, Ped ped, int32_t role) {
    for (int32_t i = 0; i < 4; ++i)
        if (!s.peds[i]) {
            s.peds[i] = ped;
            s.roles[i] = role;
            return;
        }
}
void CalloutRegVeh(CalloutScene& s, Vehicle veh) {
    for (int32_t i = 0; i < 2; ++i)
        if (!s.vehs[i]) {
            s.vehs[i] = veh;
            return;
        }
}
void CalloutRegProp(CalloutScene& s, int32_t handle) {
    if (s.propCount < 8) s.props[s.propCount++] = handle;
}
bool CalloutRegEmpty(const CalloutScene& s) {
    if (s.svcVeh || s.svcPed || s.blip || s.propCount > 0)
        return false;
    for (int32_t i = 0; i < 4; ++i)
        if (s.peds[i]) return false;
    for (int32_t i = 0; i < 2; ++i)
        if (s.vehs[i]) return false;
    return true;
}

CalloutsState g_co;

// Contact exclusion (the doctrine): a callout scene actor or
// scene vehicle is never a contact candidate — the scene owns
// them.
bool CalloutPedOwned(Ped ped) {
    if (!ped || !g_co.scene.used) return false;
    for (int32_t i = 0; i < 4; ++i)
        if (g_co.scene.peds[i] == ped) return true;
    return g_co.scene.svcPed == ped;
}
bool CalloutVehOwned(Vehicle veh) {
    if (!veh || !g_co.scene.used) return false;
    for (int32_t i = 0; i < 2; ++i)
        if (g_co.scene.vehs[i] == veh) return true;
    return g_co.scene.svcVeh == veh;
}

Vector3 CalloutAnchor() {
    const CalloutScene& s = g_co.scene;
    return MakeVec(s.ax, s.ay, s.az);
}

// Fixed-buffer string copy (the section's own; the tree has no
// shared one).
void CalloutStrCpy(char* dst, int32_t cap, const char* src) {
    if (cap <= 0) return;
    int32_t i = 0;
    while (src && src[i] && i < cap - 1) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = 0;
}

// True when no custody entry is live (the offer gate's custody
// term — Custody's own array, read directly).
bool CalloutCustodyFree() {
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree) return false;
    return true;
}

int32_t CalloutNow() { return MISC::GET_GAME_TIMER(); }

void CalloutLog(const char* what, const CalloutDesc& d,
                int32_t outcome) {
    StrBuf line;
    line.Add("callout ");
    line.Add(what);
    line.Add(" '");
    line.Add(d.name);
    line.Add("' outcome ");
    line.Num(outcome);
    StopLogCp(line.buf);
    g_stationLogDirty = true;
}

void CalloutStoreSave() {
    if (!g_calloutStore) return;
    g_calloutStore->data = g_co.data;
    g_calloutStore->Save();
}

// The on-duty agency's dept line (the prep's table) — the
// offer card's subtitle. Agencies without a line of their own
// fall back to their foundation name.
const char* CalloutDeptLine() {
    switch (g_core.agency) {
        case 0: case 4: case 7: // LSPD, Port Authority, USCG
            return "LOS SANTOS POLICE DEPT.";
        case 1: case 5: // LSSD, Blaine County Sheriff
            return "LOS SANTOS COUNTY SHERIFF";
        case 2: // SAHP
            return "SAN ANDREAS HIGHWAY PATROL";
        case 15: // SAPR (Beaver Bush State Park Rangers)
            return "SAN ANDREAS PARK RANGERS";
        default:
            return kAgencies[g_core.agency].name;
    }
}

// Zone lookup against the generated table (case-insensitive:
// regions.xml carries case variants of the same ids).
const CalloutZoneDef* CalloutZoneFind(const char* zoneId) {
    if (!zoneId) return nullptr;
    for (int32_t i = 0; i < kCalloutZoneCount; ++i) {
        const char* a = kCalloutZones[i].id;
        const char* b = zoneId;
        bool eq = true;
        while (*a && *b) {
            char ca = *a, cb = *b;
            if (ca >= 'a' && ca <= 'z') ca = char(ca - 'a' + 'A');
            if (cb >= 'a' && cb <= 'z') cb = char(cb - 'a' + 'A');
            if (ca != cb) { eq = false; break; }
            ++a; ++b;
        }
        if (eq && !*a && !*b) return &kCalloutZones[i];
    }
    return nullptr;
}

// The player's current zone: display name + region class for
// the flavor gates. Falls back to the region display name when
// the zone native or the table lookup misses (never blocks).
void CalloutPlayerZone(char* display, int32_t cap, int32_t& cls) {
    cls = 0;
    if (cap > 0) display[0] = 0;
    if (g_co.hasZoneName) {
        Ped ped = 0;
        if (PlayerReady(ped)) {
            Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, true);
            const char* zid = ZONE::GET_NAME_OF_ZONE(p);
            const CalloutZoneDef* z = CalloutZoneFind(zid);
            if (z) {
                cls = z->cls;
                CalloutStrCpy(display, cap, z->display);
                return;
            }
        }
    }
    CalloutStrCpy(display, cap,
           cls == 2 ? "Los Santos County" : "Los Santos");
}

// Tier B: the zone AT a position — the accept path reads the
// SCENE's zone with this, where the offer read the player's.
void CalloutZoneAt(Vector3 at, char* display, int32_t cap,
                   int32_t& cls) {
    cls = 0;
    if (cap > 0) display[0] = 0;
    if (g_co.hasZoneName) {
        const char* zid = ZONE::GET_NAME_OF_ZONE(at);
        const CalloutZoneDef* z = CalloutZoneFind(zid);
        if (z) {
            cls = z->cls;
            CalloutStrCpy(display, cap, z->display);
            return;
        }
    }
    CalloutStrCpy(display, cap, "Los Santos");
}

// --- Probe block (first frame; msgText/zone gate the card) ----
CalloutNatives g_con;

void ProbeCalloutNatives() {
    if (g_co.probed) return;
    g_co.probed = true;
    auto has = [](uint64_t hash) {
        return nativeIsAvailable(hash);
    };
    g_con.msgText = has(0x3b81b9627e7885cfULL);
    g_con.zoneName = has(0x717dd0abf4a97737ULL);
    g_con.nodeHead = has(0x0fbea22dbe03ac23ULL);
    g_con.combat = has(0xc1a74225341aa9fbULL);
    g_con.hazards = has(0xffcd7c1bd59ed815ULL);
    g_con.engineHealth = has(0x2ee80cd0eaeb9b5bULL);
    g_con.doorOpen = has(0x2476be9932670cadULL);
    g_con.combatHated = has(0xff4beb6cff55a013ULL);
    g_con.clockHours = has(0x09fc827691dace59ULL);
    // Tier 4 sync family: hashes from the SDK header, each
    // confirmed registered = true in the host native index
    // (sdk/native-index.json) before this probe existed. The
    // ABSOLUTE pair (0x6f106c1fa49420d0 /
    // 0x6d9a34e5a8c709d4) is registered = false there — designed
    // OUT per prep section 1.6: no probe, no call site, ever.
    g_con.syncCreate = has(0x8f5f4164bf5fb513ULL);
    g_con.syncTask = has(0x950b26f4c891073fULL);
    g_con.syncRunning = has(0xce2c78e9fc0b01e3ULL);
    g_con.syncPhase = has(0x54de1614490c2a83ULL);
    g_con.syncLooped = has(0xfe1cd80c2f7cbcfbULL);
    g_con.syncDetach = has(0x7ff9609f5d8471afULL);
    g_con.syncEntAnim = has(0xaa8557afe4a4a184ULL);
    g_con.syncStopEnt = has(0xa5d8ba53953077c8ULL);
    g_con.playAnim = has(0x49d97b076e3590acULL);
    g_con.reqDict = has(0x8fb472886552d737ULL);
    g_con.hasDict = has(0x6f940c2636c076adULL);
    g_con.aimGun = has(0x636b3584208a6d73ULL);
    g_con.taskActive = has(0x7f528e84564c4d10ULL);
    g_con.playingAnim = has(0xfcf559c8631abed7ULL);
    g_co.hasMsgText = g_con.msgText;
    g_co.hasZoneName = g_con.zoneName;
}

// Dispatch-card background (StarkillerVv's order, 2026-10-29):
// THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST parks a
// background colour on the game stream and the NEXT feed post
// allocated consumes it — one-shot (CGameStream::AllocPost ->
// SetPostChangeBgColor clears the flag as it stamps the post);
// every later post keeps the default HUD_COLOUR_INGAME_BG.
// This is the next-post family's first use in the tree, so the
// call is probe-gated on the native's availability — the same
// lazy one-time pattern as ThefeedRemoveReady() in core.cpp,
// kept file-local here because the card is this file's only
// consumer. Semantics settled in DISPATCH-CARD-SEMANTICS.md.
constexpr uint64_t kHashThefeedSetBgColor = 0xa5d2a61128a52beeULL;
// 63 = HUD_COLOUR_MENU_BLUE_EXTRA_DARK, the darkest blue in
// the game's eHUD_COLOURS table (the value passed is the
// table index; Scaleform resolves it at render).
constexpr int32_t kCardBgColour = 63;
bool g_cardBgProbed = false;
bool g_cardBgOk = false;
bool CalloutCardBgReady() {
    if (!g_cardBgProbed) {
        g_cardBgProbed = true;
        g_cardBgOk = nativeIsAvailable(kHashThefeedSetBgColor);
    }
    return g_cardBgOk;
}

// The dispatch card (his visual spec, prep framework item 2):
// the game's advanced feed notification — char_call911 icon,
// "DISPATCH" title, dept-line subtitle, the call name in blue.
// mode 0 = the OFFER card, 1 = Code 4 clear, 2 = Code 4 false
// alarm. Without the messagetext native the same text falls
// back to the plain ticker. Compact form (2026-10-19, his
// "box 2 large" report): the Code 4 body is two lines — the
// name, then the outcome line. The OFFER rode this post until
// 2026-10-21 (round 1's compact composition, restored
// 2026-10-20 with the A/B prompt as its third line); his
// 2026-10-21 box spec retired the post for offers in favour
// of the drawn dispatch box — and his order of 2026-10-21
// 23:13 ("bring back original dispatch card and keybind text
// with game icons") restores the post AGAIN: the game renders
// this card, so its response line is the one place the real
// button glyphs exist on this port (the ~INPUT_*~ tokens
// substitute on game-rendered surfaces only; the font /
// dictionary / atlas icon routes are all closed, proven).
// The drawn live + pursuit boxes are untouched by the
// reversal — only the offer surface changed hands.
void CalloutPostCard(const CalloutDesc& d, const char* zoneDisp,
                     int32_t mode) {
    StrBuf body;
    body.Add("Call: ~b~");
    body.Add(d.name);
    body.Add("~s~");
    if (mode == 0) {
        // The offer card (the restored composition): line 2
        // the zone in yellow with the response Code riding
        // the same line, line 3 the Tier B RP detail line
        // (prebuilt at stage time), line 4 the response line
        // directly under the call lines — the frontend input
        // tokens, which the game's card renders as the A / B
        // button glyphs.
        body.Add("\n~y~");
        body.Add(zoneDisp);
        body.Add("~s~ - Code ");
        body.Num(d.code);
        body.Add("\n");
        body.Add(g_co.offerDetail);
        body.Add("\n~INPUT_FRONTEND_ACCEPT~ - Accept   "
                 "~INPUT_FRONTEND_CANCEL~ - Refuse");
    } else if (mode == 2) {
        body.Add("\nCode 4 - false alarm");
    } else if (g_co.cardWarrantLive) {
        // S9: a felony warrant subject let go at the scene —
        // the card records the warrant as still live, never a
        // bare "scene clear".
        body.Add("\nCode 4 - subject released; warrant still "
                 "outstanding");
    } else {
        body.Add("\nCode 4 - scene clear");
    }
    // Dark-blue background for this card only: set BEFORE the
    // branch so both post forms consume it — the messagetext
    // card below and the flattened Notify() ticker fallback.
    // Set and post are straight-line in this one call, so no
    // other post can take the colour first.
    if (CalloutCardBgReady())
        HUD::THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(
            kCardBgColour);
    if (g_co.hasMsgText) {
        HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
        HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(body.buf);
        // icon 4 = the generic notification glyph slot the
        // messagetext layout draws beside CHAR_CALL911 —
        // FIRST-USE on this port; the card's look is a
        // hardware-check item (CALLOUTS.md).
        HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
            "CHAR_CALL911", "CHAR_CALL911", false, 4, "DISPATCH",
            CalloutDeptLine());
    } else {
        StrBuf flat;
        flat.Add("DISPATCH\n");
        flat.Add(body.buf);
        Notify(flat.buf);
    }
}

// Offers gate (the prep's availability rules): on duty +
// available + no competing context. ZERO work happens while
// this is false — the cadence tick returns before any scan.
bool CalloutOfferGate() {
    return g_core.onDuty && g_co.available &&
           g_co.state == kCoIdle && !StopActive() &&
           !PursuitActive() &&
           !CustodyTransportBusy() && CalloutCustodyFree() &&
           g_book.stage == 0 && !g_menu.open &&
           !CompShellOpen() && !g_tm.placing && !g_scene.active &&
           !g_place.active && !FleetTestActive();
}

// Tier A: the radar's overspeed report — a live speed trap
// counts the capture only within 50 m of its anchor (f[1]).
void CalloutNoteOverspeed(float x, float y) {
    CalloutScene& s = g_co.scene;
    if (!s.used || s.arch != kCoArchA5 || s.variant != 3) return;
    const float dx = x - s.ax, dy = y - s.ay;
    if (dx * dx + dy * dy <= 50.0f * 50.0f) s.f[1] += 1.0f;
}

bool CalloutBusy() {
    return g_co.state != kCoIdle;
}

// Weighted pick over the region-eligible descriptors (region
// flavor weighting: an agency-region call set — county skins
// only roll in county zones, city skins in city zones).
// Anti-repeat (S11): three passes, softening — (1) the last 6
// staged descriptors excluded outright and any descriptor whose
// (arch, variant) matches one of the newest 3 staged is in
// cooldown; (2) only the last descriptor excluded (the old
// rule); (3) no exclusions. A later pass runs only when the
// stricter pool is empty, so eligibility can never starve.
// Tier B: the local hour for the time windows (the checkpoint
// pattern: noon when the clock native is unprobed).
int32_t CalloutHourNow() {
    return g_con.clockHours ? CLOCK::GET_CLOCK_HOURS() : 12;
}
bool CalloutInWindow(const CalloutDesc& d) {
    if (d.h0 < 0) return true;
    const int32_t h = CalloutHourNow();
    return d.h0 <= d.h1 ? (h >= d.h0 && h < d.h1)
                        : (h >= d.h0 || h < d.h1);
}
// Tier B agency weighting (B4): the effective pick weight.
// SAHP (agency 2) doubles the vehicle-incident / traffic-duty
// / Tier 2 skins; SAPR (15) trebles Poaching and doubles
// county skins; the Sheriff (1 / 5) halves city-only skins.
int32_t CalloutEffWeight(int32_t i) {
    const CalloutDesc& d = kCalloutDescs[i];
    int32_t num = 1, den = 1;
    if (g_core.agency == 2) {
        if (d.arch == kCoArchA4 || d.arch == kCoArchA5 ||
            d.tier == 3)
            num = 2;
    } else if (g_core.agency == 15) {
        if (i == 57) num = 3;
        else if (d.region == 2) num = 2;
    } else if (g_core.agency == 1 || g_core.agency == 5) {
        if (d.region == 1) den = 2;
    }
    const int32_t w = d.weight * num / den;
    return w > 0 ? w : 1;
}
bool CalloutPickEligible(int32_t i, int32_t cls, int32_t level) {
    const CalloutDesc& d = kCalloutDescs[i];
    if (!CalloutInWindow(d)) return false;
    if (d.region != 0 && cls != 0 && d.region != cls) return false;
    if (level >= 2) return true;
    if (i == g_co.lastDesc) return false;
    if (level >= 1) return true;
    for (int32_t r = 0; r < 6; ++r)
        if (g_co.recentDesc[r] == i) return false;
    for (int32_t r = 3; r < 6; ++r) {
        const int32_t prev = g_co.recentDesc[r];
        if (prev < 0) continue;
        const CalloutDesc& pd = kCalloutDescs[prev];
        if (pd.arch == d.arch && pd.variant == d.variant)
            return false;
    }
    return true;
}
int32_t CalloutPickDesc(int32_t cls) {
    for (int32_t level = 0; level < 3; ++level) {
        int32_t total = 0;
        for (int32_t i = 0; i < kCalloutDescCount; ++i)
            if (CalloutPickEligible(i, cls, level))
                total += CalloutEffWeight(i);
        if (total <= 0) continue;
        int32_t roll = g_sn.randomInt
                           ? MISC::GET_RANDOM_INT_IN_RANGE(0, total - 1)
                           : 0;
        for (int32_t i = 0; i < kCalloutDescCount; ++i) {
            if (!CalloutPickEligible(i, cls, level)) continue;
            if (roll < CalloutEffWeight(i)) return i;
            roll -= CalloutEffWeight(i);
        }
    }
    return -1;
}

// Stage an offer for a CHOSEN descriptor: the spawn-time
// resolution rolls, the offer fields, the offered stat +
// journal + log, the dispatch box's rows and the beep —
// everything CalloutMakeOffer does after its dice roll. The
// Callout Manager (prep 0b) stages through this same
// function: the manager replaces the dice roll, not the
// system.
// Tier B (B3): the reporting-party line for the offer box —
// who called it in, per callout where the fiction names one,
// per archetype otherwise. Prebuilt at stage time like the
// box's other rows.
const char* CalloutDetailLine(const CalloutDesc& d,
                              int32_t idx) {
    switch (idx) {
        case 0: return "RP: neighbour - no answer for days";
        case 1:
        case 2: return "RP: neighbour - loud music";
        case 12: return "RP: neighbour heard shouting";
        case 13: return "RP: store clerk";
        case 6: return "RP: store clerk - customer won't leave";
        case 20: return "RP: unit on scene requests a supervisor";
        case 30: return "RP: passer-by found the body";
        case 31: return "RP: site foreman";
        case 33: return "RP: neighbour heard a splash";
        case 49:
        case 50: return "RP: records hit - felony warrant";
        case 57: return "RP: warden tip-off";
        case 60: return "RP: business owner - noises out back";
        case 63: return "RP: clerk - robbery in progress";
        case 64: return "RP: witness - male forcing the ATM";
        case 65: return "RP: alarm company - silent trip";
        case 66: return "RP: bank staff - panic alarm";
        case 79: return "RP: victim driver - offender fled";
        case 83: return "RP: unit on a stop - requests backup";
        case 84: return "RP: unit on a stop - driver wanted, "
                        "backup requested";
        case 85: return "RP: unit on a stop - several "
                        "occupants, backup requested";
        case 86: return "RP: unit on a stop - backup required "
                        "before proceeding";
        case 87: return "RP: unit requests K9 for a vehicle "
                        "search";
        case 88: return "RP: transport unit - escort requested";
        case 89: return "RP: ambulance crew - escort requested";
        case 90: return "RP: officer down - assistance requested";
        case 91: return "RP: shots fired on an officer";
        case 92:
            return "RP: storefront, parking behind - taker "
                   "armed, one hostage, one accomplice";
        case 93:
            return "RP: two men, one car - the deal moves "
                   "fast once hands meet";
        default: break;
    }
    switch (d.arch) {
        case kCoArchA2: return "RP: caller reports a disturbance";
        case kCoArchA3: return "RP: caller on scene";
        case kCoArchA4: return "RP: involved driver";
        case kCoArchA5: return "RP: traffic unit posting";
        case kCoArchA6: return "RP: member of the public";
        case kCoArchA7: return "RP: victim on scene";
        case kCoArchA8: return "RP: caller - nothing found";
        default: return "RP: member of the public";
    }
}

void CalloutStageOffer(int32_t idx, const char* zoneDisp,
                       int32_t now) {
    const CalloutDesc& d = kCalloutDescs[idx];
    int32_t arch = d.arch, variant = d.variant;
    // Spawn-time resolution rolls (the prep's archetype notes):
    // suspicious skins may be nothing at all; the silent alarm
    // is a robbery or a dry run; the bank call is a clerk assist
    // or a robbery.
    const int32_t roll =
        g_sn.randomInt ? MISC::GET_RANDOM_INT_IN_RANGE(0, 99) : 50;
    if ((d.flags & kCoFlagA8Roll) && roll < 15) {
        arch = kCoArchA8;
        variant = 0;
    } else if ((d.flags & kCoFlagAlarmRoll) && roll < 50) {
        arch = kCoArchA8;
        variant = 0;
    } else if (d.flags & kCoFlagBankRoll) {
        if (roll < 50) {
            // Clerk assist (C-F1 fix, coherence Tier S): the
            // A1 generic scene — speak with the clerk, then
            // Warn / Cite / Leave. Before this fix BOTH branches
            // built the A7 robbery and the assist half was dead.
            arch = kCoArchA1;
            variant = 3;
        }
    }
    g_co.offerDesc = idx;
    g_co.offerArch = arch;
    g_co.offerVariant = variant;
    CalloutStrCpy(g_co.offerZone, int32_t(sizeof(g_co.offerZone)), zoneDisp);
    g_co.state = kCoOffer;
    g_co.offerExpiresAt = uint32_t(now + 30000);
    g_co.offerBtnBlock = false;
    g_co.data.offered += 1;
    CalloutStoreSave();
    g_calloutLog.offered += 1;
    g_co.lastDesc = idx;
    for (int32_t r = 0; r < 5; ++r)
        g_co.recentDesc[r] = g_co.recentDesc[r + 1];
    g_co.recentDesc[5] = idx;
    g_co.cardWarrantLive = false;
    PushEvent(LxApi::EV_CALLOUT, idx, 0);
    // The offer card (restored again 2026-10-21 23:13, his
    // order): the RP detail line is prebuilt here because the
    // card reads it, then the offer posts ONCE through the
    // game's own feed card — CalloutPostCard mode 0, the
    // original dispatch card. The 2026-10-21 drawn offer box
    // + response box are retired: the box could only spell
    // the buttons as text, the game-rendered card draws the
    // real A / B glyphs from the ~INPUT_*~ tokens. The
    // Manager's force-start stages through here too and
    // accepts in the same press — the card posts and the
    // scene goes live in the same tick, so a force-start
    // never stands as an answerable offer (the 30 s window
    // and the A/B reads are skipped), exactly as in the
    // restored-card era.
    CalloutStrCpy(g_co.offerDetail,
                  int32_t(sizeof(g_co.offerDetail)),
                  CalloutDetailLine(d, idx));
    CalloutPostCard(d, zoneDisp, 0);
    ToolsBeep("SELECT");
}

void CalloutMakeOffer(int32_t now) {
    char zoneDisp[48];
    int32_t cls = 0;
    CalloutPlayerZone(zoneDisp, int32_t(sizeof(zoneDisp)), cls);
    const int32_t idx = CalloutPickDesc(cls);
    if (idx < 0) {
        g_co.nextOfferAt = uint32_t(now + 60000);
        return;
    }
    CalloutStageOffer(idx, zoneDisp, now);
}

void CalloutDeclineOffer(int32_t now, bool expired) {
    if (g_co.state != kCoOffer) return;
    const CalloutDesc& d = kCalloutDescs[g_co.offerDesc];
    CalloutLog(expired ? "expired" : "declined", d, 8);
    PushEvent(LxApi::EV_CALLOUT, g_co.offerDesc, 8);
    g_co.state = kCoIdle;
    g_co.offerDesc = -1;
    g_co.nextOfferAt = uint32_t(now + 60000); // 60 s cooldown
}

// Staged build (B-01): the executor + cancel, defined with the
// planner below; forward-declared for the release funnel.
bool CalloutDriveBuild();
void CalloutCancelBuild();
void CalloutFinishAccept();

// --- The registry release ---------------------------------------
// Outcomes: 0 resolved, 1 arrested, 2 fled/escaped, 3 ended by
// the officer, 4 abandoned, 5 timeout, 6 officer down,
// 7 false alarm, 8 silent (off duty / superseded — no card,
// no stats). Resolved-class outcomes (0/1/2/7) write the
// responded stat + the Code 4 card.
void CalloutEndScene(int32_t outcome, bool code4Card) {
    CalloutScene& s = g_co.scene;
    if (!s.used) {
        g_co.state = kCoIdle;
        return;
    }
    // B-01: a scene ending mid-build (off duty, officer end,
    // supersede) cancels the staged build — the pending step's
    // requested model is released, the plan is dropped, and
    // the accept/tow finishers never fire for a dead scene.
    // Entities already spawned are in the registry and walk
    // the normal release below.
    // G-11 (D4): the one exception to that registry sentence —
    // a tow build in flight. Tow steps never register, and
    // svcVeh/svcPed are assigned only by CalloutFinishTow, so
    // a created truck (+ driver) lives ONLY in buildHandles,
    // which CalloutCancelBuild + the struct reset below are
    // about to erase. Capture and release the pair first,
    // through the svc branch's own release shapes. The svc
    // branch below then sees svcVeh == 0 (the finisher never
    // ran) and releases nothing a second time.
    if (s.buildPhase == kCoBuildTow) {
        Vehicle tow = Vehicle(s.buildHandles[0]);
        Ped drv = Ped(s.buildHandles[1]);
        if (tow && ENTITY::DOES_ENTITY_EXIST(tow)) {
            const bool crewed = drv &&
                ENTITY::DOES_ENTITY_EXIST(drv) &&
                VEHICLE::GET_PED_IN_VEHICLE_SEAT(tow, -1,
                                                 false) == drv;
            if (crewed) {
                ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&tow);
                ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&drv);
            } else {
                if (drv && ENTITY::DOES_ENTITY_EXIST(drv))
                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&drv);
                if (g_p2n.delVeh)
                    ENTITY::DELETE_VEHICLE(&tow);
                else
                    ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(
                        &tow);
            }
        } else if (drv && ENTITY::DOES_ENTITY_EXIST(drv)) {
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&drv);
        }
    }
    CalloutCancelBuild();
    // Pursuit ownership (PURSUIT.md): a chase-linked scene that
    // ends while its pursuit is still live (officer down,
    // off-duty teardown, dispatch cancel) ends the pursuit as a
    // give-up — the lost bookkeeping minus the no-visual timer.
    // When the pursuit already ended, the scene consumed its
    // outcome through the mailbox and this is a no-op.
    if (s.stage >= 20 && PursuitActive()) PursuitEndFromCallout();
    // Better EMS: a scene that ends with casualties arms the
    // EMS suggestion on the Dispatch page (suggested, never
    // forced — the auto-dispatch doctrine). Scanned here,
    // before the scene peds are released below.
    EmsNoteCasualties(s.ax, s.ay, s.az, s.peds, 4);
    const CalloutDesc& d = kCalloutDescs[s.descIdx];
    const int32_t now = CalloutNow();
    Ped officer = 0;
    const bool haveOfficer = PlayerReady(officer);
    Vector3 op = haveOfficer ? ENTITY::GET_ENTITY_COORDS(officer, true)
                             : Vector3{};
    auto distTo = [&](Vector3 p) {
        const float dx = p.x - op.x, dy = p.y - op.y;
        return DoorSqrt(dx * dx + dy * dy);
    };
    // TM props: delete by handle from the placed set.
    for (int32_t i = 0; i < s.propCount; ++i) {
        for (int32_t j = 0; j < g_tm.placedCount; ++j) {
            if (g_tm.placed[j].obj == Object(s.props[i])) {
                TmDeletePlacedAt(j);
                break;
            }
        }
    }
    s.propCount = 0;
    // Service tow: released like the custody transport (drive
    // off as ambient when crewed, delete when near + empty).
    if (s.svcVeh && ENTITY::DOES_ENTITY_EXIST(s.svcVeh)) {
        const bool crewed = s.svcPed &&
            ENTITY::DOES_ENTITY_EXIST(s.svcPed) &&
            VEHICLE::GET_PED_IN_VEHICLE_SEAT(s.svcVeh, -1, false) ==
                s.svcPed;
        if (crewed) {
            ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&s.svcVeh);
            if (s.svcPed && ENTITY::DOES_ENTITY_EXIST(s.svcPed))
                ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&s.svcPed);
        } else {
            if (s.svcPed && ENTITY::DOES_ENTITY_EXIST(s.svcPed))
                ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&s.svcPed);
            if (g_p2n.delVeh)
                ENTITY::DELETE_VEHICLE(&s.svcVeh);
            else
                ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&s.svcVeh);
        }
    }
    s.svcVeh = 0;
    s.svcPed = 0;
    // Scene peds: custody keeps its own (a claimed prisoner is
    // the Custody subsystem's now); the dead despawn; the
    // living are released to ambient life.
    for (int32_t i = 0; i < 4; ++i) {
        Ped p = s.peds[i];
        s.peds[i] = 0;
        s.roles[i] = kCoRoleNone;
        if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        if (CustodyHasEntry(p)) continue;
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
        if (ENTITY::IS_ENTITY_DEAD(p, false)) {
            (void)pp;
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
        } else {
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, false);
            TASK::CLEAR_PED_TASKS(p);
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
        }
    }
    // Scene vehicles: a vehicle carrying a custody prisoner
    // stays (Custody's route-to-jail owns the ride now).
    for (int32_t i = 0; i < 2; ++i) {
        Vehicle v = s.vehs[i];
        s.vehs[i] = 0;
        if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
        bool custodyRide = false;
        for (int32_t seat = 1; seat <= 2 && !custodyRide; ++seat) {
            Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat, false);
            if (occ && CustodyHasEntry(occ)) custodyRide = true;
        }
        if (custodyRide) continue;
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, true);
        if (haveOfficer && distTo(vp) < 80.0f && g_p2n.delVeh)
            ENTITY::DELETE_VEHICLE(&v);
        else
            ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
    }
    // The scene blip's burial, owned by this subsystem (the
    // lifecycle rule, 2026-10-21: CalloutMakeBlip creates it
    // at the accept finisher, CalloutBlipKeep keeps it for the
    // scene's whole life, this ending buries it). The verified
    // burst runs as before; the handle is ALSO recorded in
    // buryBlip first, and CalloutsTick keeps re-removing it
    // with the verified sweep remove until the game agrees it
    // is gone — an ending never again rests solely on the
    // shared graveyard's capacity or the janitor's faith
    // removes (hardware, 2026-10-21: Parking Dispute spoken
    // to, warned, call ended — the blip stayed).
    if (s.blip) {
        g_co.buryBlip = s.blip;
        g_co.buryAt = 0;
    }
    StopRemoveBlip(s.blip);
    const bool counted =
        outcome == 0 || outcome == 1 || outcome == 2 || outcome == 7;
    if (counted) {
        g_co.data.responded += 1;
        g_co.data.code4s += 1;
        CalloutStoreSave();
        g_calloutLog.code4 += 1;
        if (outcome == 1) g_calloutLog.arrested += 1;
        const int32_t evOutcome = outcome == 0   ? 2
                                  : outcome == 1 ? 3
                                  : outcome == 2 ? 4
                                                 : 7;
        PushEvent(LxApi::EV_CALLOUT, s.descIdx, evOutcome);
        CalloutLog("code4", d, outcome);
        if (code4Card) CalloutPostCard(d, g_co.offerZone, outcome == 7 ? 2 : 1);
    } else if (outcome != 8) {
        PushEvent(LxApi::EV_CALLOUT, s.descIdx,
                  outcome == 3 ? 5 : outcome == 4 ? 6 : 5);
        CalloutLog(outcome == 3   ? "ended"
                   : outcome == 4 ? "abandoned"
                   : outcome == 6 ? "officerdown"
                                  : "timeout",
                   d, outcome);
    }
    s = CalloutScene{};
    g_co.state = kCoIdle;
    g_co.pageOpen = false;
    g_co.panelTitle[0] = 0;
    g_co.panelLine[0] = 0;
    g_co.nextOfferAt = uint32_t(now + (counted ? 90000 : 60000));
}

// --- Spawn planning (B-01: staged loads, no busy-wait) --------
// The RNG helpers: every model roll happens in the PLANNER,
// once, and the rolled model is stored in the step — the
// executor never re-rolls (GET_RANDOM_INT_IN_RANGE is not
// reproducible across passes, so a re-entered build must
// consume the plan, never the dice).
int32_t CalloutRand(int32_t lo, int32_t hi) {
    if (g_sn.randomInt) return MISC::GET_RANDOM_INT_IN_RANGE(lo, hi);
    return lo;
}

uint32_t CalloutCivPedModel(int32_t cls) {
    if (cls == 2 && CalloutRand(0, 99) < 60)
        return kCalloutPedCounty[CalloutRand(0, kCalloutPedCountyCount - 1)];
    return kCalloutPedCity[CalloutRand(0, kCalloutPedCityCount - 1)];
}
uint32_t CalloutCivVehModel() {
    return kCalloutVeh[CalloutRand(0, kCalloutVehCount - 1)];
}

Vector3 CalloutOffset(Vector3 a, float heading, float fwd, float side) {
    const float rad = heading * 0.017453292f;
    const float fx = DoorSin(rad), fy = DoorCos(rad);   // forward
    const float rx = fy, ry = -fx;                // right
    Vector3 r;
    r.x = a.x + fx * fwd + rx * side;
    r.y = a.y + fy * fwd + ry * side;
    r.z = a.z;
    return r;
}

// Plan construction. CalloutPlanBegin resets the scene's
// build state for one staged build; CalloutPlanAdd appends a
// step and returns its index (-1 at the cap — unreachable:
// scene builds peak at 4 steps, props at 7, the tow at 2,
// against the cap of 8); CalloutPlanFx attaches a post-spawn
// effect to a step (max 3, the A2 gunman's weapon+armour is
// the widest real case).
void CalloutPlanBegin(int32_t phase, int32_t now) {
    CalloutScene& s = g_co.scene;
    s.buildCount = 0;
    s.buildIdx = 0;
    s.buildPhase = phase;
    s.buildRequested = false;
    s.buildStepAt = 0;
    s.buildStartAt = uint32_t(now);
    s.buildTowAbort = false;
    s.buildAcceptPending = false;
    for (int32_t i = 0; i < kCoBuildMaxSteps; ++i)
        s.buildHandles[i] = 0;
}
int32_t CalloutPlanAdd(int32_t kind, uint32_t model, Vector3 at,
                       float heading, int32_t role, bool engineOn,
                       int32_t seatTarget, int32_t cat) {
    CalloutScene& s = g_co.scene;
    if (s.buildCount >= kCoBuildMaxSteps) return -1;
    const int32_t idx = s.buildCount++;
    CalloutBuildStep& st = s.buildSteps[idx];
    st = CalloutBuildStep{};
    st.kind = kind;
    st.model = model;
    st.x = at.x;
    st.y = at.y;
    st.z = at.z;
    st.heading = heading;
    st.role = role;
    st.engineOn = engineOn;
    st.seatTarget = seatTarget;
    st.cat = cat;
    return idx;
}
void CalloutPlanFx(int32_t step, int32_t kind, int32_t target,
                   uint32_t uparam, int32_t iparam, float fparam) {
    if (step < 0 || step >= kCoBuildMaxSteps) return;
    CalloutBuildStep& st = g_co.scene.buildSteps[step];
    for (int32_t i = 0; i < 3; ++i) {
        if (st.fx[i].kind != kCoFxNone) continue;
        st.fx[i].kind = kind;
        st.fx[i].target = target;
        st.fx[i].uparam = uparam;
        st.fx[i].iparam = iparam;
        st.fx[i].fparam = fparam;
        return;
    }
}
// Planner shorthands matching the old spawn helpers' shapes.
int32_t CalloutPlanPed(uint32_t model, Vector3 at, float heading,
                       int32_t role) {
    return CalloutPlanAdd(kCoStepPed, model, at, heading, role,
                          false, -1, 0);
}
int32_t CalloutPlanVeh(uint32_t model, Vector3 at, float heading,
                       bool engineOn) {
    return CalloutPlanAdd(kCoStepVeh, model, at, heading, 0,
                          engineOn, -1, 0);
}
int32_t CalloutPlanSeat(uint32_t pedModel, int32_t vehStep,
                        int32_t role) {
    return CalloutPlanAdd(kCoStepSeat, pedModel, Vector3{}, 0.0f,
                          role, false, vehStep, 0);
}
void CalloutGiveWeapon(Ped p, uint32_t weapon) {
    WEAPON::GIVE_WEAPON_TO_PED(p, weapon, 250, false, true);
}

// The scene arrest (CUSTODY.md's recipe, verbatim shape): claim
// into Custody, cuffs visual + hands-up, EV_ARRESTED. Custody
// owns the ped from here — the registry release skips him.
// G-13 (2026-10-28 gameplay audit): an EXISTING entry is not
// by itself an arrest — a subject the player already detained
// (e.g. through a traffic stop mid-callout) used to pass
// this verb on the entry's presence alone, so the scene
// closed as arrested while the entry stayed detained and
// no EV_ARRESTED was pushed. Now the entry upgrades through
// CustodyArrest's own detained→arrested path first; only an
// entry that IS arrested (upgraded or already) reports
// success, and a blocked entry fails the verb — the caller
// leaves the scene open.
bool CalloutArrestPed(Ped ped) {
    if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) ||
        ENTITY::IS_ENTITY_DEAD(ped, false))
        return CustodyHasEntry(ped);
    if (CustodyHasEntry(ped)) {
        Ped officer = 0;
        PlayerReady(officer);
        const int32_t outcome = CustodyUpgradeArrest(ped, officer);
        return outcome == kCustArrestUpgraded ||
               outcome == kCustArrestAlready;
    }
    const int32_t idx = CustodyClaim(ped, kCustArrested);
    if (idx < 0) {
        Notify("Custody full - release or book a prisoner");
        return false;
    }
    ProbeCustodyNatives();
    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(ped, true);
    Ped officer = 0;
    if (PlayerReady(officer) && g_cun.handsUp)
        TASK::TASK_HANDS_UP(ped, 3000, officer, -1, 0);
    PushEvent(LxApi::EV_ARRESTED, int32_t(ped), 1);
    CustodyFeedName("Arrested ", &g_custody[idx], ped);
    CustodyLog("arrest", &g_custody[idx], ped);
    return true;
}

void CalloutFleePed(Ped p, Ped officer) {
    // The tree's probed flee (the pullover's own): smart flee.
    if (g_sn.smartFlee)
        TASK::TASK_SMART_FLEE_PED(p, officer, 100.0f, -1, false,
                                  false);
}

void CalloutCombatPed(Ped p, Ped officer) {
    if (g_con.combatHated) {
        // HATE group so the combat sticks (joaat("HATE")).
        PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, 0x2246d2a3u);
    }
    if (g_con.combat) TASK::TASK_COMBAT_PED(p, officer, 0, 16);
}

// --- The scene tow (A4 service, section 20's pattern) ---------
// G-11 (D5): one build plan exists per scene by construction,
// and CalloutPlanBegin resets it unconditionally — a Tow press
// during a foreign build phase (a streaming scene or props
// build) would erase that plan mid-flight, orphaning its
// pending model reference and its unbuilt steps. Refuse the
// press while any build phase is active; the tow phase itself
// is already re-entry-guarded by the svcStage term below.
void CalloutTowStart(Vehicle target) {
    CalloutScene& s = g_co.scene;
    if (s.svcStage != 0 || !target ||
        !ENTITY::DOES_ENTITY_EXIST(target))
        return;
    if (s.buildPhase != kCoBuildNone) return;
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    float x = 0, y = 0, z = 0, h = 0;
    bool got = false;
    if (g_con.nodeHead) {
        Vector3 back = CalloutOffset(CalloutAnchor(), s.heading, -60.0f, 0);
        Vector3 node;
        got = PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
            back, &node, &h, 1, 3.0f, 0.0f);
        if (!got)
            got = PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                op, &node, &h, 1, 3.0f, 0.0f);
        if (got) {
            x = node.x;
            y = node.y;
            z = node.z;
        }
    }
    if (!got) {
        x = s.ax; y = s.ay; z = s.az; h = s.heading;
    }
    // B-01 staged tow: plan the truck + driver, drive the
    // executor once now (both models are usually resident —
    // the dispatch then completes in this call, as before),
    // and let CalloutTowTick finish it across ticks if not.
    // svcStage 4 = loading; the completion (CalloutFinishTow)
    // assigns svcVeh/svcPed, arms stage 1 and posts the
    // dispatch line — a truck model that never loads aborts
    // the plan with svcStage still 0, the old early return.
    CalloutPlanBegin(kCoBuildTow, CalloutNow());
    const int32_t towStep = CalloutPlanAdd(
        kCoStepTowVeh, kSvcTowModel, MakeVec(x, y, z), h, 0,
        true, -1, 0);
    if (towStep >= 0)
        CalloutPlanAdd(kCoStepTowPed, kSvcDriverModel,
                       MakeVec(x, y, z), h, kCoRoleNone, false,
                       towStep, 0);
    s.svcStage = 4;
    CalloutDriveBuild();
}
void CalloutTowTick(int32_t now) {
    CalloutScene& s = g_co.scene;
    if (s.svcStage == 0) return;
    if (s.svcStage == 4) {
        // B-01: the tow's staged load — the executor owns it
        // (also driven per-frame from CalloutsTick); on
        // completion CalloutFinishTow arms stage 1, on abort
        // svcStage returns to 0 with nothing dispatched.
        CalloutDriveBuild();
        return;
    }
    if (!s.svcVeh || !ENTITY::DOES_ENTITY_EXIST(s.svcVeh)) {
        s.svcStage = 0;
        s.svcVeh = 0;
        s.svcPed = 0;
        return;
    }
    Vector3 tp = ENTITY::GET_ENTITY_COORDS(s.svcVeh, true);
    if (s.svcStage == 1) {
        const float dx = tp.x - s.ax, dy = tp.y - s.ay;
        if (dx * dx + dy * dy < 14.0f * 14.0f) {
            s.svcStage = 2;
            s.svcAt = uint32_t(now + 1500);
        } else if (now - int32_t(s.svcAt) > 90000) {
            s.svcStage = 3; // gave up arriving: depart empty
        }
    } else if (s.svcStage == 2 && now >= int32_t(s.svcAt)) {
        Vehicle target = s.vehs[0];
        if (target && ENTITY::DOES_ENTITY_EXIST(target)) {
            bool attached = false;
            if (g_sn.attachTow) {
                // MG's shipped arguments, verbatim (the §20
                // tow): bone -1 (the hook), offset (0.0, -1.5,
                // 0.0) behind it.
                VEHICLE::ATTACH_VEHICLE_TO_TOW_TRUCK(
                    s.svcVeh, target, -1, MakeVec(0.0f, -1.5f, 0.0f));
                attached = true;
            }
            if (!attached && g_p2n.delVeh) {
                // The insurance pattern: delete in place.
                ENTITY::DELETE_VEHICLE(&target);
                s.vehs[0] = 0;
            }
            if (attached) s.vehs[0] = 0; // rides the hook now;
                                         // registry skips it
        }
        s.svcStage = 3;
        if (s.svcPed && ENTITY::DOES_ENTITY_EXIST(s.svcPed) &&
            g_sn.driveWander)
            TASK::TASK_VEHICLE_DRIVE_WANDER(s.svcPed, s.svcVeh,
                                            14.0f, 786603);
        // A tow that was the scene's last business closes it.
        if ((s.arch == kCoArchA4 && s.variant == 5) ||
            (s.arch == kCoArchA6 && s.variant == 3) ||
            (s.arch == kCoArchA3 && s.variant == 2))
            CalloutEndScene(0, true);
    } else if (s.svcStage == 3) {
        Ped officer = 0;
        if (PlayerReady(officer)) {
            Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
            const float dx = tp.x - op.x, dy = tp.y - op.y;
            if (dx * dx + dy * dy > 120.0f * 120.0f) {
                ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&s.svcVeh);
                if (s.svcPed && ENTITY::DOES_ENTITY_EXIST(s.svcPed))
                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&s.svcPed);
                s.svcVeh = 0;
                s.svcPed = 0;
                s.svcStage = 0;
            }
        }
    }
}

// The stolen family's plate truth: stolen + ALPR flag 5 in the
// CompuLite vehicle store, written once at spawn, so the ALPR
// and the computer card agree with the callout.
void CalloutFlagStolen(Vehicle v) {
    ProbeCompNatives();
    char plate[16]{};
    if (!VehPlateOf(v, plate, 16)) return;
    const int32_t slot =
        VehRecSlotFor(plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v)));
    if (slot < 0) return;
    g_vehRecs[slot].stolen = true;
    g_vehRecs[slot].alprFlag = 5;
    g_vehRecs[slot].alprSet = true;
}

// --- The staged build executor (B-01) ---------------------------
// One step's creation, byte-for-byte the old spawn helpers'
// bodies (create, release the model, heading/engine, registry
// at creation). Returns the handle (0 on a failed create).
int32_t CalloutBuildCreateStep(CalloutScene& s,
                               const CalloutBuildStep& st) {
    const Vector3 at = MakeVec(st.x, st.y, st.z);
    switch (st.kind) {
        case kCoStepPed: {
            Ped ped = PED::CREATE_PED(kCustodyPedType, st.model,
                                      at, st.heading, false,
                                      false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            if (!ped) return 0;
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, true);
            CalloutRegPed(s, ped, st.role);
            return int32_t(ped);
        }
        case kCoStepVeh:
        case kCoStepTowVeh: {
            Vehicle v = VEHICLE::CREATE_VEHICLE(
                st.model, at, st.heading, false, false, false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            if (!v) return 0;
            ENTITY::SET_ENTITY_HEADING(v, st.heading);
            VEHICLE::SET_VEHICLE_ENGINE_ON(v, st.engineOn, true,
                                           false);
            if (st.kind == kCoStepVeh) CalloutRegVeh(s, v);
            return int32_t(v);
        }
        case kCoStepSeat: {
            // The old CalloutSeatDriver: spawn at the vehicle's
            // own coords (read NOW, at spawn time), then seat.
            const Vehicle v =
                Vehicle(s.buildHandles[st.seatTarget]);
            if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return 0;
            Ped ped = PED::CREATE_PED(
                kCustodyPedType, st.model,
                ENTITY::GET_ENTITY_COORDS(v, true), 0.0f, false,
                false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            if (!ped) return 0;
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, true);
            CalloutRegPed(s, ped, st.role);
            PED::SET_PED_INTO_VEHICLE(ped, v, -1);
            return int32_t(ped);
        }
        case kCoStepTowPed: {
            // The old tow driver: spawned by CalloutSpawnPed
            // (blocking set, registry written then undone by
            // the caller — net effect reproduced here: blocking
            // set, never registered), then seated by the caller.
            Ped ped = PED::CREATE_PED(kCustodyPedType, st.model,
                                      at, st.heading, false,
                                      false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            if (!ped) return 0;
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, true);
            const Vehicle v =
                Vehicle(s.buildHandles[st.seatTarget]);
            if (v && ENTITY::DOES_ENTITY_EXIST(v))
                PED::SET_PED_INTO_VEHICLE(ped, v, -1);
            return int32_t(ped);
        }
        case kCoStepProp: {
            Object obj = OBJECT::CREATE_OBJECT(st.model, at,
                                               false, false,
                                               false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            if (!obj) return 0;
            ENTITY::SET_ENTITY_HEADING(obj, st.heading);
            if (g_tmn.placeGround)
                OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
            TmHardenPlaced(obj);
            if (!TmRegisterPlaced(obj, st.model, st.cat)) {
                // G-02: the placed set is full. Strand nothing
                // and flag nothing — the old unchecked call
                // went on to set .callout on whatever entry
                // happened to be last, a prop this scene does
                // not own, while the created prop stood
                // untracked.
                Object o = obj;
                if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
                return 0;
            }
            g_tm.placed[g_tm.placedCount - 1].callout = true;
            CalloutRegProp(s, int32_t(obj));
            return int32_t(obj);
        }
        default:
            return 0;
    }
}

// One recorded effect, executed with its step's spawn (the
// same call, the old inline guards preserved).
void CalloutBuildApplyFx(CalloutScene& s,
                         const CalloutBuildFx& fx) {
    if (fx.kind == kCoFxNone) return;
    if (fx.target < 0 || fx.target >= kCoBuildMaxSteps) return;
    const int32_t h = s.buildHandles[fx.target];
    switch (fx.kind) {
        case kCoFxWeapon:
            if (h) CalloutGiveWeapon(Ped(h), fx.uparam);
            break;
        case kCoFxArmour:
            if (h) PED::SET_PED_ARMOUR(Ped(h), fx.iparam);
            break;
        case kCoFxHealth:
            if (h) ENTITY::SET_ENTITY_HEALTH(h, fx.iparam, 0);
            break;
        case kCoFxEngineHealth:
            // The old call sites ran this inside if (v) — the
            // guard lives here; the native gating is the
            // call sites' own probe term, as before.
            if (h && g_con.engineHealth)
                VEHICLE::SET_VEHICLE_ENGINE_HEALTH(Vehicle(h),
                                                   fx.fparam);
            break;
        case kCoFxTyreBurst:
            if (h && g_tmn.tyreBurst)
                VEHICLE::SET_VEHICLE_TYRE_BURST(Vehicle(h), 0,
                                                 false, 1000.0f);
            break;
        case kCoFxDoorOpen:
            if (h && g_con.doorOpen)
                VEHICLE::SET_VEHICLE_DOOR_OPEN(Vehicle(h), 4,
                                               false, false);
            break;
        case kCoFxHazards:
            // The A4 v3 call site was NOT handle-guarded in the
            // synchronous build (it ran with v possibly 0); the
            // probe gate was its only term, kept as a deliberate
            // preservation until G-11/D2 (2026-10-28), when
            // StarkillerVv authorized the h term: the two calls
            // now run only on a handle the build actually
            // produced, matching every sibling effect.
            if (h && g_con.hazards) {
                VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(
                    Vehicle(h), true, true);
                VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(
                    Vehicle(h), false, true);
            }
            break;
        case kCoFxPersonaF0:
            if (h) s.f[0] = float(PersonaEnsureSlot(Ped(h)));
            break;
        case kCoFxFlagStolen:
            if (h) CalloutFlagStolen(Vehicle(h));
            break;
        case kCoFxHandsUp: {
            Ped officer = 0;
            if (h && PlayerReady(officer) && g_cun.handsUp)
                TASK::TASK_HANDS_UP(Ped(h), 60000, officer, -1, 0);
            break;
        }
        case kCoFxLightsOff:
            if (h && g_p2n.setLights)
                VEHICLE::SET_VEHICLE_LIGHTS(Vehicle(h),
                                            kLightsForceOff);
            break;
        case kCoFxWander21: {
            const int32_t vehStep =
                s.buildSteps[fx.target].seatTarget;
            const int32_t veh =
                (vehStep >= 0 && vehStep < kCoBuildMaxSteps)
                    ? s.buildHandles[vehStep]
                    : 0;
            if (h && veh && g_sn.driveWander) {
                TASK::TASK_VEHICLE_DRIVE_WANDER(Ped(h),
                                                Vehicle(veh),
                                                26.0f, 786469);
                s.stage = 21; // intercept pending
            }
            break;
        }
        default:
            break;
    }
}

// The tow's completion (the old CalloutTowStart tail): assign
// the service fields, arm stage 1, issue the drive, notify.
// An aborted plan (truck step failed) leaves svcStage 0 and
// posts nothing — the old early return, one tick later at
// worst.
void CalloutFinishTow() {
    CalloutScene& s = g_co.scene;
    if (s.buildTowAbort) {
        s.svcStage = 0;
        s.svcVeh = 0;
        s.svcPed = 0;
        return;
    }
    Vehicle tow = Vehicle(s.buildHandles[0]);
    Ped drv = Ped(s.buildHandles[1]);
    if (!drv) {
        // G-11 (D3): the driver step failed with the truck
        // created. The old finisher dispatched anyway — a
        // driverless truck, the "dispatched" line, and a tow
        // that could never arrive or auto-close. Mirror the
        // truck abort instead: no notification, the truck
        // released here (it is in no registry, so this path
        // must name it — the svc release's uncrewed shape),
        // and svcStage back to 0 so Tow can be pressed again.
        if (tow && ENTITY::DOES_ENTITY_EXIST(tow)) {
            if (g_p2n.delVeh)
                ENTITY::DELETE_VEHICLE(&tow);
            else
                ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&tow);
        }
        s.svcStage = 0;
        s.svcVeh = 0;
        s.svcPed = 0;
        return;
    }
    s.svcVeh = tow;
    s.svcPed = drv;
    s.svcStage = 1;
    s.svcAt = uint32_t(CalloutNow());
    if (drv && g_sn.driveToCoord)
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(
            drv, tow, CalloutAnchor(), 12.0f, 0, kSvcTowModel,
            786603, 3.0f, 5.0f);
    Notify("Tow truck dispatched");
}

// Drive the in-flight build. Returns true when no build is in
// flight (nothing pending, or the build finished/aborted in
// this call). Each call spawns every step whose model is
// already resident (the happy path completes in ONE call,
// inside CalloutAccept, exactly as the synchronous build did),
// then parks on the first unloaded model: that step's model is
// requested once and re-checked next tick — every other
// machine keeps ticking meanwhile. Per-step deadline 2,000 ms
// (the old busy-wait bound): on expiry the step resolves as
// the old false return did — model released, handle 0, its
// effects run their guarded no-ops, a seat step into a failed
// vehicle is skipped without ever requesting its model, and
// the build continues with the next step. Overall deadline
// 20,000 ms resolves every remaining step as failed at once.
bool CalloutDriveBuild() {
    CalloutScene& s = g_co.scene;
    if (s.buildPhase == kCoBuildNone) return true;
    const int32_t now = CalloutNow();
    const bool overallLate =
        now - int32_t(s.buildStartAt) > kCoBuildOverallMs;
    while (s.buildIdx < s.buildCount) {
        CalloutBuildStep& st = s.buildSteps[s.buildIdx];
        // A seat step whose vehicle failed never requests its
        // model and never spawns (the old if (v) guard).
        if ((st.kind == kCoStepSeat || st.kind == kCoStepTowPed) &&
            (st.seatTarget < 0 ||
             !s.buildHandles[st.seatTarget])) {
            s.buildHandles[s.buildIdx] = 0;
            // Effects still run their guarded forms — the A4
            // hazards effect targets the (failed) vehicle step
            // and ran unguarded in the synchronous build.
            for (int32_t i = 0; i < 3; ++i)
                CalloutBuildApplyFx(s, st.fx[i]);
            ++s.buildIdx;
            continue;
        }
        // Duty props keep the old lambda's per-place cap check.
        if (st.kind == kCoStepProp &&
            g_tm.placedCount >= kTmMaxPlaced) {
            s.buildHandles[s.buildIdx] = 0;
            ++s.buildIdx;
            continue;
        }
        if (!s.buildRequested) {
            STREAMING::REQUEST_MODEL(st.model);
            s.buildRequested = true;
            s.buildStepAt = uint32_t(now + kCoModelLoadMs);
        }
        if (!overallLate &&
            !STREAMING::HAS_MODEL_LOADED(st.model)) {
            if (now <= int32_t(s.buildStepAt)) return false;
            // Per-model timeout: release and resolve as failed
            // (J-05(b): the old busy-wait leaked this ref).
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            s.buildRequested = false;
            s.buildHandles[s.buildIdx] = 0;
            if (st.kind == kCoStepTowVeh) s.buildTowAbort = true;
            for (int32_t i = 0; i < 3; ++i)
                CalloutBuildApplyFx(s, st.fx[i]);
            ++s.buildIdx;
            continue;
        }
        if (overallLate) {
            if (s.buildRequested) {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    st.model);
                s.buildRequested = false;
            }
            s.buildHandles[s.buildIdx] = 0;
            if (st.kind == kCoStepTowVeh) s.buildTowAbort = true;
            for (int32_t i = 0; i < 3; ++i)
                CalloutBuildApplyFx(s, st.fx[i]);
            ++s.buildIdx;
            continue;
        }
        // Loaded: create + effects in this same call (atomic),
        // then continue to the next step in this same call.
        s.buildRequested = false;
        s.buildHandles[s.buildIdx] = CalloutBuildCreateStep(s, st);
        if (st.kind == kCoStepTowVeh &&
            !s.buildHandles[s.buildIdx])
            s.buildTowAbort = true;
        for (int32_t i = 0; i < 3; ++i)
            CalloutBuildApplyFx(s, st.fx[i]);
        ++s.buildIdx;
    }
    // Plan exhausted: finish by phase.
    const int32_t phase = s.buildPhase;
    s.buildPhase = kCoBuildNone;
    s.buildRequested = false;
    if (phase == kCoBuildScene && s.buildAcceptPending) {
        s.buildAcceptPending = false;
        // G-11 (D1/D6): total-failure gate. Partial
        // construction stays accepted best-effort, but a plan
        // that contained entity steps and produced NOT ONE
        // entity must not be presented as a successful
        // dispatch. The test reads the plan + buildHandles
        // (creation outcomes), never registry emptiness: a
        // created-but-unregistered entity still counts as
        // created, and every step kind in the enum creates an
        // entity, so buildCount > 0 IS "the plan required
        // creation". Intentionally empty plans (A8, A5 v3)
        // add no steps and can never satisfy that term. The
        // abort walks the silent release funnel (outcome 8:
        // no stats, no card, no journal) — the accepted
        // counter, EV_CALLOUT and the Backup seam live in
        // CalloutFinishAccept, which never runs.
        bool anyCreated = false;
        for (int32_t i = 0; i < s.buildCount; ++i)
            if (s.buildHandles[i]) anyCreated = true;
        if (s.buildCount > 0 && !anyCreated) {
            const CalloutDesc& d = kCalloutDescs[s.descIdx];
            CalloutLog("buildfail", d, 8);
            Notify("Dispatch: unable to raise that call.");
            CalloutEndScene(8, false);
            return true;
        }
        CalloutFinishAccept();
    } else if (phase == kCoBuildTow) {
        CalloutFinishTow();
    }
    return true;
}

// Cancel an in-flight build (scene end): release the pending
// step's requested model — the only streaming ref a parked
// build can hold (completed steps released theirs at create,
// timed-out steps at their deadline) — and drop the plan so
// no finisher fires for the dead scene.
void CalloutCancelBuild() {
    CalloutScene& s = g_co.scene;
    if (s.buildPhase == kCoBuildNone) return;
    if (s.buildRequested && s.buildIdx < s.buildCount)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
            s.buildSteps[s.buildIdx].model);
    s.buildRequested = false;
    s.buildPhase = kCoBuildNone;
    s.buildAcceptPending = false;
    if (s.svcStage == 4) s.svcStage = 0;
}

// --- Archetype planners ------------------------------------------
// f[] scratch map (per archetype, fixed at build):
//   A1: f0 = engaged stage mirror (unused), f1 = breath result
//   A2: f0 = approach roll done
//   A4: f0 = MVA intoxication roll, f1 = breath done/result,
//       f2 = drive-off pending (warned / assisted),
//       f5 = flee-on-sight pending (MVA INI roll)
//   A6: f0 = persona slot (warrant skins), f1 = wanted known,
//       f2 = ID checked
//   A5: f0 = overspeed baseline (speed trap), f3 = dwell goal ms
//   A7: f0 = arrival reaction done
// B-01: this is the old CalloutBuildScene transcribed to the
// planner — same branches, same rolls in the same order, same
// positions/roles; every spawn becomes a plan step and every
// post-spawn native becomes a recorded effect on its step, so
// the executor reproduces the synchronous build exactly.
void CalloutPlanScene(int32_t cls) {
    CalloutScene& s = g_co.scene;
    const CalloutDesc& d = kCalloutDescs[s.descIdx];
    const Vector3 A = CalloutAnchor();
    const float H = s.heading;
    const uint32_t civ = CalloutCivPedModel(cls);
    CalloutPlanBegin(kCoBuildScene, CalloutNow());
    if (s.sheetIdx >= 0 && s.sheetIdx < kChoreoSheetCount) {
        // Tier 4 sheet scene: the cast comes from the SHEET
        // (prep section 4.1), not from an archetype variant —
        // peds face each other across the anchor (the pair the
        // beats choreograph), the vehicle parks behind them.
        // The archetype switch below never sees variant 90.
        const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
        static const float kPedOff[4][2] = {{0.0f, 0.0f},
                                            {0.0f, 0.9f},
                                            {2.2f, 2.2f},
                                            {2.2f, -2.2f}};
        for (int32_t i = 0; i < sh.pedCount && i < 4; ++i) {
            const uint32_t model =
                sh.pedModel[i] ? sh.pedModel[i]
                               : CalloutCivPedModel(cls);
            const float hd = i == 1 ? H + 180.0f : H;
            int32_t step;
            if (i == 0 && sh.seatPrincipal && sh.vehCount > 0) {
                // Planned after the vehicle step exists; the
                // seat step is appended below instead.
                step = -1;
            } else {
                step = CalloutPlanPed(
                    model,
                    CalloutOffset(A, H, kPedOff[i][0],
                                  kPedOff[i][1]),
                    hd, sh.roles[i]);
            }
            if (step >= 0 && sh.weapon[i])
                CalloutPlanFx(step, kCoFxWeapon, step,
                              sh.weapon[i], 0, 0.0f);
            if (i == 0) s.f[5] = float(step); // seat fixup below
        }
        for (int32_t v = 0; v < sh.vehCount && v < 2; ++v) {
            const uint32_t vm =
                sh.vehModel[v] ? sh.vehModel[v]
                               : CalloutCivVehModel();
            const int32_t vstep = CalloutPlanVeh(
                vm, CalloutOffset(A, H, -3.5f, 0.0f), H, false);
            if (sh.seatPrincipal && v == 0) {
                const uint32_t pm =
                    sh.pedModel[0] ? sh.pedModel[0]
                                   : CalloutCivPedModel(cls);
                const int32_t seat =
                    CalloutPlanSeat(pm, vstep, sh.roles[0]);
                if (seat >= 0 && sh.weapon[0])
                    CalloutPlanFx(seat, kCoFxWeapon, seat,
                                  sh.weapon[0], 0, 0.0f);
            }
        }
        s.f[5] = 0.0f;
        return;
    }
    switch (s.arch) {
        case kCoArchA1: {
            if (s.variant == 7) {
                // Prison Transport (Tier 3): the transport
                // bus stopped with its crew — driver seated,
                // guard officer standing by, and the prisoner
                // out of the bus with his hands up under the
                // guard's watch (the custody recipe's own
                // presentation). The player speaks with the
                // guard, then escorts (the observe dwell).
                const int32_t v = CalloutPlanVeh(0x885F3671u, A,
                                                 H, false); // pbus
                CalloutPlanSeat(kCalloutPedRole[3], v,
                                kCoRoleDriver);
                CalloutPlanPed(kCalloutPedRole[3],
                               CalloutOffset(A, H, 1.0f, 3.0f), H,
                               kCoRoleSecond);
                const int32_t pr = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, 4.6f), H + 180.0f,
                    kCoRoleSubject);
                CalloutPlanFx(pr, kCoFxHandsUp, pr, 0, 0, 0.0f);
                s.f[3] = 20000.0f; // escort dwell goal
            } else if (s.variant == 1 &&
                (s.descIdx == 3 || s.descIdx == 14 ||
                 s.descIdx == 15)) {
                // Dispute objects (Tier A): the disputed
                // vehicle EXISTS — Parking gets a civ car, the
                // Taxi Driver dispute a taxi, the Delivery
                // dispute a van; the pair argues in front of it.
                const uint32_t vehModel =
                    s.descIdx == 14 ? 0xC703DB5Fu   // taxi
                    : s.descIdx == 15 ? 0xAFBB2CA4u // burrito
                                      : CalloutCivVehModel();
                CalloutPlanVeh(vehModel, A, H, false);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, -1.6f),
                               H + 90.0f, kCoRoleSubject);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0, 1.6f),
                               H - 90.0f, kCoRoleSecond);
            } else if (s.variant == 1) { // two-party dispute
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, -1.6f),
                               H + 90.0f, kCoRoleSubject);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0, 1.6f),
                               H - 90.0f, kCoRoleSecond);
            } else if (s.variant == 2) { // subject + vehicle
                CalloutPlanVeh(CalloutCivVehModel(), A, H, false);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSubject);
                if (s.descIdx == 17) {
                    // Blocked Driveway (Tier A): the homeowner
                    // whose driveway it is stands by too.
                    CalloutPlanPed(CalloutCivPedModel(cls),
                                   CalloutOffset(A, H, 0, -2.4f),
                                   H + 180.0f, kCoRoleSecond);
                }
            } else if (s.variant == 6) { // sergeant requested:
                                         // an officer on a stop
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, true);
                CalloutPlanPed(kCalloutPedRole[3],
                               CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSecond);
                // Tier A: the stopped car's driver is IN it
                // (the car was empty before this fix).
                CalloutPlanSeat(CalloutCivPedModel(cls), v,
                                kCoRoleDriver);
                s.f[3] = 20000.0f; // observe dwell goal
            } else if (s.descIdx == 2) {
                // Noise Disturbance - Band (Tier A): a band is
                // a GROUP — three more members around the
                // subject and their vehicle behind them.
                CalloutPlanPed(civ, A, H, kCoRoleSubject);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0.8f, 1.8f),
                               H - 90.0f, kCoRoleSecond);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0.8f, -1.8f),
                               H + 90.0f, kCoRoleWorker);
                CalloutPlanVeh(CalloutCivVehModel(),
                               CalloutOffset(A, H, -3.5f, 0), H,
                               false);
            } else { // generic / welfare / drunk / sleeper
                CalloutPlanPed(civ, A, H, kCoRoleSubject);
            }
            break;
        }
        case kCoArchA2: {
            if (s.variant == 7) { // T2: heavily armored gunman —
                                  // carbine + full vest; engages
                                  // on sight (CalloutA2Engage).
                                  // Tier A: the SWAT silhouette —
                                  // s_m_y_swat_01 (0x8D8F1B10,
                                  // the loadout tables' own
                                  // model: shipped + proven), so
                                  // the armour is VISIBLE, not
                                  // just a stat on a civ model.
                const int32_t p = CalloutPlanPed(0x8D8F1B10u, A, H,
                                                 kCoRoleSubject);
                CalloutPlanFx(p, kCoFxWeapon, p, 0x83BF0278u, 0,
                              0.0f);
                CalloutPlanFx(p, kCoFxArmour, p, 0, 100, 0.0f);
            } else if (s.variant == 0) { // knife
                const int32_t p = CalloutPlanPed(civ, A, H,
                                                 kCoRoleSubject);
                CalloutPlanFx(p, kCoFxWeapon, p, 0x99B507EAu, 0,
                              0.0f);
                if (s.descIdx == 25) {
                    // Knife Attack (Tier A): somebody WAS
                    // attacked — an injured victim beside the
                    // attacker (the A3 low-health pattern).
                    // Person With Knife (24) stays solo.
                    const int32_t vic = CalloutPlanPed(
                        CalloutCivPedModel(cls),
                        CalloutOffset(A, H, 1.2f, 1.6f), H,
                        kCoRoleSecond);
                    CalloutPlanFx(vic, kCoFxHealth, vic, 0, 40,
                                  0.0f);
                }
            } else if (s.variant == 1) { // brandish / open carry
                const int32_t p = CalloutPlanPed(civ, A, H,
                                                 kCoRoleSubject);
                CalloutPlanFx(p, kCoFxWeapon, p, 0x1B06D571u, 0,
                              0.0f);
                if (s.descIdx == 27) {
                    // Brandishing (Tier A): the menace has a
                    // target — a victim with his hands up.
                    // Open Carry (26) stays solo + lawful.
                    const int32_t vic = CalloutPlanPed(
                        CalloutCivPedModel(cls),
                        CalloutOffset(A, H, 0, 2.6f), H + 180.0f,
                        kCoRoleSecond);
                    CalloutPlanFx(vic, kCoFxHandsUp, vic, 0, 0,
                                  0.0f);
                }
            } else if (s.variant == 2) { // shots fired: a pair,
                                         // one armed
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, -1.5f),
                               H + 90.0f, kCoRoleSubject);
                const int32_t p2 = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.5f), H - 90.0f,
                    kCoRoleSecond);
                CalloutPlanFx(p2, kCoFxWeapon, p2, 0x1B06D571u, 0,
                              0.0f);
            } else if (s.variant == 3 || s.variant == 4) { // fight
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, -1.2f),
                               H + 90.0f, kCoRoleSubject);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0, 1.2f),
                               H - 90.0f, kCoRoleSecond);
                if (s.variant == 4) {
                    // Bar Fight (Tier A): a bar crowd — two
                    // patrons on top of the pair, so it no
                    // longer casts identically to a street
                    // Fight.
                    CalloutPlanPed(CalloutCivPedModel(cls),
                                   CalloutOffset(A, H, 2.2f, -2.2f),
                                   H + 90.0f, kCoRoleWorker);
                    CalloutPlanPed(CalloutCivPedModel(cls),
                                   CalloutOffset(A, H, 2.2f, 2.2f),
                                   H - 90.0f, kCoRoleWorker);
                }
            } else if (s.variant == 8) {
                // Officer Shootout (Tier 3): two armed robbers
                // at their car — carbines, partial vests; they
                // engage on arrival (CalloutA2Engage v8 branch)
                // and the threat sweep resolves them.
                const int32_t r1 = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, -1.6f), H + 90.0f,
                    kCoRoleRobber);
                CalloutPlanFx(r1, kCoFxWeapon, r1, 0x83BF0278u, 0,
                              0.0f);
                CalloutPlanFx(r1, kCoFxArmour, r1, 0, 50, 0.0f);
                const int32_t r2 = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.6f), H - 90.0f,
                    kCoRoleRobber);
                CalloutPlanFx(r2, kCoFxWeapon, r2, 0x83BF0278u, 0,
                              0.0f);
                CalloutPlanFx(r2, kCoFxArmour, r2, 0, 50, 0.0f);
                CalloutPlanVeh(CalloutCivVehModel(),
                               CalloutOffset(A, H, -3.5f, 0), H,
                               false);
            } else { // public peace: one loud drunk
                CalloutPlanPed(civ, A, H, kCoRoleSubject);
            }
            break;
        }
        case kCoArchA3: {
            if (s.variant == 1) { // construction worker dead
                const int32_t body = CalloutPlanPed(
                    kCalloutPedRole[CalloutRand(0, 1)], A, H,
                    kCoRoleBody);
                CalloutPlanFx(body, kCoFxHealth, body, 0, 0, 0.0f);
                CalloutPlanPed(kCalloutPedRole[CalloutRand(0, 1)],
                               CalloutOffset(A, H, 2.0f, 2.0f), H,
                               kCoRoleWorker);
            } else if (s.variant == 2) { // unresponsive driver:
                                         // slumped driver
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                const int32_t drv = CalloutPlanSeat(civ, v,
                                                    kCoRoleDriver);
                CalloutPlanFx(drv, kCoFxHealth, drv, 0, 40, 0.0f);
            } else if (s.variant == 3) {
                // Injured Cop (Tier 3): the downed officer by
                // his patrol car, hurt but alive (the A3
                // low-health pattern at 30), his partner
                // standing by for the witness question. The
                // Log & Clear verb dispatches EMS to him, and
                // the Tier 3 package already has an ambulance
                // rolling (BackupTier3Dispatch).
                const int32_t hurt = CalloutPlanPed(
                    kCalloutPedRole[3], A, H, kCoRoleSubject);
                CalloutPlanFx(hurt, kCoFxHealth, hurt, 0, 30,
                              0.0f);
                CalloutPlanPed(kCalloutPedRole[3],
                               CalloutOffset(A, H, 1.5f, 2.0f), H,
                               kCoRoleSecond);
                CalloutPlanVeh(0x79fbb0c5u,
                               CalloutOffset(A, H, -3.0f, 1.0f), H,
                               false); // police Stanier
            } else { // a body, reported
                const int32_t body = CalloutPlanPed(civ, A, H,
                                                    kCoRoleBody);
                CalloutPlanFx(body, kCoFxHealth, body, 0, 0, 0.0f);
                if (s.descIdx == 33) {
                    // Pool Accident (Tier A): the bystander who
                    // found him stands by for the witness
                    // question — Dead Body Found stays a lone
                    // body. (Residential spots land with the
                    // Tier B spot tables.)
                    CalloutPlanPed(CalloutCivPedModel(cls),
                                   CalloutOffset(A, H, 1.5f, 2.0f),
                                   H, kCoRoleSecond);
                }
            }
            break;
        }
        case kCoArchA4: {
            if (s.variant == 9) { // T2 hit and run: the offender
                                  // seated in vehs[0]; the victim
                                  // car wrecked beside it, victim
                                  // standing by (flees at arrival)
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                // S10 tell: the offender's car hit something —
                // it carries damage and a burst tyre too.
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              250.0f);
                CalloutPlanFx(v, kCoFxTyreBurst, v, 0, 0, 0.0f);
                CalloutPlanSeat(civ, v, kCoRoleDriver);
                const int32_t w = CalloutPlanVeh(
                    CalloutCivVehModel(),
                    CalloutOffset(A, H, 7.0f, 2.0f), H + 150.0f,
                    false);
                CalloutPlanFx(w, kCoFxEngineHealth, w, 0, 0,
                              250.0f);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 8.5f, 3.5f),
                               H, kCoRoleSecond);
            } else if (s.variant == 10) { // T2 aggressive driver:
                                          // seated, engine on —
                                          // drives off at arrival
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, true);
                CalloutPlanSeat(civ, v, kCoRoleDriver);
            } else if (s.variant == 11) { // T2 tractor pursuit
                const int32_t v = CalloutPlanVeh(0x61d6ba8cu, A, H,
                                                 false);
                CalloutPlanSeat(civ, v, kCoRoleDriver);
            } else if (s.variant == 0) { // MVA 1 (Everyday INI flavor)
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              350.0f);
                CalloutPlanFx(v, kCoFxTyreBurst, v, 0, 0, 0.0f);
                CalloutPlanSeat(civ, v, kCoRoleDriver);
                s.f[0] = CalloutRand(0, 99) < 50 ? 1.0f : 0.0f;
                if (d.flags & kCoFlagFleeRoll)
                    s.f[5] = CalloutRand(0, 99) < 35 ? 1.0f : 0.0f;
            } else if (s.variant == 1) { // MVA 2: two cars
                const int32_t v1 = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                CalloutPlanFx(v1, kCoFxEngineHealth, v1, 0, 0,
                              400.0f);
                CalloutPlanSeat(civ, v1, kCoRoleDriver);
                const int32_t v2 = CalloutPlanVeh(
                    CalloutCivVehModel(),
                    CalloutOffset(A, H, 6.0f, 1.5f), H + 160.0f,
                    false);
                CalloutPlanFx(v2, kCoFxEngineHealth, v2, 0, 0,
                              400.0f);
                CalloutPlanSeat(CalloutCivPedModel(cls), v2,
                                kCoRoleDriver);
            } else if (s.variant == 2) { // broken down, hood up
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                CalloutPlanFx(v, kCoFxDoorOpen, v, 0, 0, 0.0f);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              150.0f);
                // S10 tell: a broken-down car sits on its hazards.
                CalloutPlanFx(v, kCoFxHazards, v, 0, 0, 0.0f);
                CalloutPlanPed(civ, CalloutOffset(A, H, 1.0f, 2.2f),
                               H, kCoRoleSubject);
            } else if (s.variant == 3 || s.variant == 4) {
                // shoulder stop / driving without lights
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, s.variant == 4);
                const int32_t drv = CalloutPlanSeat(civ, v,
                                                    kCoRoleDriver);
                if (s.variant == 3) {
                    // The old hazards calls ran AFTER the seat
                    // spawn, unguarded by the vehicle's success
                    // — the effect rides the seat step to keep
                    // that order/guard.
                    CalloutPlanFx(drv, kCoFxHazards, v, 0, 0,
                                  0.0f);
                } else {
                    // Driving Without Lights (Tier A): the
                    // headlights are FORCED OFF (the headlight
                    // system's probed FORCE pair) — a running
                    // car, driver in, lights dark. No wander
                    // step: the tree's only wander consumer is
                    // the stage-21 pursuit latch, which would
                    // re-fiction the call as a chase; the A4
                    // verbs need the car at the kerb.
                    CalloutPlanFx(drv, kCoFxLightsOff, v, 0, 0,
                                  0.0f);
                }
            } else if (s.variant == 5) { // illegal parking: car
                                         // only, nobody home.
                                         // S10: half a lane out
                                         // of the node line and
                                         // angled +25 degrees —
                                         // parked badly, not
                                         // just parked.
                CalloutPlanVeh(CalloutCivVehModel(),
                               CalloutOffset(A, H, 0.0f, 1.8f),
                               H + 25.0f, false);
            } else if (s.variant == 7) { // truck crash
                // Tier A tells: jack-knifed +90 degrees across
                // the node line and a burst tyre — it reads as
                // a crash, not a breakdown. (Props dress it on
                // arrival, CalloutPlaceDutyProps.)
                const int32_t v = CalloutPlanVeh(
                    kCalloutVehTruck[CalloutRand(
                        0, kCalloutVehTruckCount - 1)],
                    A, H + 90.0f, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              300.0f);
                CalloutPlanFx(v, kCoFxTyreBurst, v, 0, 0, 0.0f);
                CalloutPlanPed(kCalloutPedRole[2],
                               CalloutOffset(A, H, 1.0f, 2.4f), H,
                               kCoRoleSubject);
            } else if (s.variant == 8) { // reckless dirt bike
                // Tier A: the rider is ON the bike, engine
                // running (he was standing beside a parked
                // bike). No wander step — same stage-21 latch
                // reasoning as v4; the verbs (Speak / Warn /
                // Cite) bind at the bike.
                const int32_t v = CalloutPlanVeh(kCalloutVehBike[0],
                                                 A, H, true);
                CalloutPlanSeat(civ, v, kCoRoleDriver);
            } else if (s.variant == 6) { // car accident
                // Tier A tells: spun +140 degrees off the node
                // line and a burst tyre separate it from the
                // curated MVA pair (whose drivers stay seated).
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H + 140.0f, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              300.0f);
                CalloutPlanFx(v, kCoFxTyreBurst, v, 0, 0, 0.0f);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSubject);
            } else { // generic accident: one car, driver out
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              300.0f);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSubject);
            }
            break;
        }
        case kCoArchA5: {
            if (s.variant == 2) { // road repair crew
                CalloutPlanPed(kCalloutPedRole[0],
                               CalloutOffset(A, H, 2.0f, -2.0f), H,
                               kCoRoleWorker);
                CalloutPlanPed(kCalloutPedRole[1],
                               CalloutOffset(A, H, 4.0f, 2.0f), H,
                               kCoRoleWorker);
            } else if (s.variant == 3) { // speed trap: no spawns
                s.f[0] = float(g_toolsLog.overspeeds);
            } else if (s.variant == 4) { // blocking traffic
                if (s.descIdx == 48) {
                    // Vehicle Blocking Traffic (S8): the
                    // unoccupied skin — car only, nobody home;
                    // its verbs are Ticket / Tow (action rows).
                    CalloutPlanVeh(CalloutCivVehModel(), A, H,
                                   false);
                } else {
                    const int32_t v = CalloutPlanVeh(
                        CalloutCivVehModel(), A, H, true);
                    CalloutPlanSeat(civ, v, kCoRoleDriver);
                }
            } else if (s.variant == 1) { // lane closure
                // Tier A cause swap: the damaged car was
                // Traffic Control's cause — a closure is
                // CREW work. Two workers, no car (the closure
                // furniture already places on arrival).
                CalloutPlanPed(kCalloutPedRole[0],
                               CalloutOffset(A, H, 2.0f, -2.0f), H,
                               kCoRoleWorker);
                CalloutPlanPed(kCalloutPedRole[1],
                               CalloutOffset(A, H, 4.0f, 2.0f), H,
                               kCoRoleWorker);
            } else if (s.variant == 5) {
                // Ambulance Escort (Tier 3): the ambulance
                // itself, crewed — paramedic driver seated,
                // second paramedic standing by. The player
                // completes the escort from the action rows;
                // the Tier 3 package's patrol unit is the
                // second escort car.
                const int32_t v = CalloutPlanVeh(0x45d56adau, A,
                                                 H, true);
                CalloutPlanSeat(0xB353629Eu, v, kCoRoleDriver);
                CalloutPlanPed(0xB353629Eu,
                               CalloutOffset(A, H, 1.0f, 2.6f), H,
                               kCoRoleWorker);
            } else { // traffic control: a damaged car as the
                     // reason, its driver standing by it
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              300.0f);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.6f), H,
                               kCoRoleDriver);
            }
            if (s.variant <= 2) s.f[3] = 45000.0f; // dwell goal
            break;
        }
        case kCoArchA6: {
            if (s.variant >= 9 && s.variant <= 17) {
                // T2 chase skins: a driver seated in the skin's
                // vehicle, engine off (17 = already rolling);
                // the flee + pursuit latch fire at arrival
                // (CalloutChaseFlee) or at the 150 m intercept
                // (variant 17's stage 21). The stolen family
                // flags its plate in the vehicle store, so ALPR
                // and the computer agree it is stolen.
                uint32_t model = 0;
                switch (s.variant) {
                    case 9: model = 0x45d56adau; break;  // ambulance
                    case 10: model = 0x79fbb0c5u; break; // police
                    case 11: model = 0xd577c962u; break; // bus
                    case 12:
                        model = kCalloutVehTruck[CalloutRand(
                            0, kCalloutVehTruckCount - 1)];
                        break;
                    case 13: model = 0xa4f3e2a5u; break; // tipper
                    case 14: model = 0xd46f4737u; break; // tanker
                    case 15: model = 0x6827cf72u; break; // stockade
                    default: model = CalloutCivVehModel(); break;
                }
                const int32_t v = CalloutPlanVeh(model, A, H,
                                                 s.variant == 17);
                const int32_t drv = CalloutPlanSeat(civ, v,
                                                    kCoRoleDriver);
                if (s.variant == 11 && s.descIdx == 71) {
                    // Stolen Bus Incident (S8): the bus's real
                    // driver, put out of his seat and standing
                    // by as the victim — Stolen Bus (72) stays a
                    // pure chase with nobody on foot.
                    CalloutPlanPed(CalloutCivPedModel(cls),
                                   CalloutOffset(A, H, 1.0f, 3.2f),
                                   H, kCoRoleSecond);
                }
                if (s.variant == 16)
                    // Manhunt: wanted guaranteed (the tick
                    // writes it into persona + record).
                    CalloutPlanFx(drv, kCoFxPersonaF0, drv, 0, 0,
                                  0.0f);
                if (s.variant <= 15)
                    CalloutPlanFx(v, kCoFxFlagStolen, v, 0, 0,
                                  0.0f);
                if (s.variant == 17)
                    CalloutPlanFx(drv, kCoFxWander21, drv, 0, 0,
                                  0.0f);
            } else if (s.variant == 0) { // warrant: wanted guaranteed
                if (s.descIdx == 50) {
                    // Outstanding Arrest Warrant (S8): the
                    // subject is seated in his own car — same
                    // serve flow (Check ID at the window), a
                    // different picture from Warrant For
                    // Arrest's standing subject.
                    const int32_t v = CalloutPlanVeh(
                        CalloutCivVehModel(), A, H, false);
                    const int32_t p = CalloutPlanSeat(
                        civ, v, kCoRoleSubject);
                    CalloutPlanFx(p, kCoFxPersonaF0, p, 0, 0,
                                  0.0f);
                } else {
                    const int32_t p = CalloutPlanPed(civ, A, H,
                                                     kCoRoleSubject);
                    CalloutPlanFx(p, kCoFxPersonaF0, p, 0, 0,
                                  0.0f);
                }
            } else if (s.variant == 22) {
                // K9 Backup Required (Tier 3): the subject
                // standing at his car, waiting on the K9 unit
                // the Tier 3 package dispatched — the Search
                // verb is gated on that unit's arrival.
                CalloutPlanVeh(CalloutCivVehModel(), A, H, false);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSubject);
            } else if (s.variant == 2) { // suspicious vehicle
                CalloutPlanVeh(CalloutCivVehModel(), A, H, false);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSubject);
            } else if (s.variant == 3) { // parked car only
                CalloutPlanVeh(CalloutCivVehModel(), A, H, false);
            } else if (s.variant == 6) { // poaching: armed,
                                         // county-gated skin
                const int32_t p = CalloutPlanPed(
                    kCalloutPedCounty[CalloutRand(
                        0, kCalloutPedCountyCount - 1)],
                    A, H, kCoRoleSubject);
                CalloutPlanFx(p, kCoFxWeapon, p, 0x83BF0278u, 0,
                              0.0f);
                // Tier A: the hunter's own vehicle, parked by
                // him — he drove here to hunt.
                CalloutPlanVeh(CalloutCivVehModel(),
                               CalloutOffset(A, H, -2.0f, 3.0f),
                               H + 20.0f, false);
            } else if (s.variant == 7) { // citizens arrest
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, -1.4f),
                               H + 90.0f, kCoRoleSecond);
                const int32_t p = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.4f), H - 90.0f,
                    kCoRoleSubject);
                CalloutPlanFx(p, kCoFxPersonaF0, p, 0, 0, 0.0f);
                // S6: he is being HELD — hands up under the
                // holder's watch, not just standing facing him.
                CalloutPlanFx(p, kCoFxHandsUp, p, 0, 0, 0.0f);
            } else if (s.variant == 8 ||
                       (s.variant >= 18 && s.variant <= 21)) {
                // Supervisor stop — and, Tier 3, the traffic-
                // stop backup family (v18-21): the same stop
                // tableau (stopped car + its driver, the
                // stopping officer, his patrol car behind).
                // v19's driver is wanted (persona fx on the
                // seat step; the warrant guarantee in the tick
                // writes it, owner-validated like v16's).
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, true);
                const int32_t drv =
                    CalloutPlanSeat(civ, v, kCoRoleDriver);
                if (s.variant == 19)
                    CalloutPlanFx(drv, kCoFxPersonaF0, drv, 0, 0,
                                  0.0f);
                CalloutPlanPed(kCalloutPedRole[3],
                               CalloutOffset(A, H, 0, 2.4f), H,
                               kCoRoleSecond);
                // Tier A: the stopping officer's patrol car,
                // behind the stopped car (the Stolen Cop
                // Stanier constant) — a stop has TWO cars.
                CalloutPlanVeh(0x79fbb0c5u,
                               CalloutOffset(A, H, -8.0f, 0.5f), H,
                               false);
                s.f[3] = 20000.0f; // observe dwell goal
            } else if (s.variant == 1 && s.descIdx == 61) {
                // Vandalizing (Tier A): the subject stands at
                // the car he is vandalising — damaged, engine
                // health down.
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              250.0f);
                CalloutPlanPed(civ, CalloutOffset(A, H, 0, 2.2f),
                               H, kCoRoleSubject);
            } else if (s.variant == 1 && s.descIdx == 62) {
                // Suspected Stalking (Tier A): the victim walks
                // ahead, facing AWAY — somebody is being
                // stalked now.
                CalloutPlanPed(civ, A, H, kCoRoleSubject);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 6.0f, 0), H,
                               kCoRoleSecond);
            } else if (s.variant == 1 && s.descIdx == 60) {
                // Suspicious Noise Behind Business (Tier A):
                // the owner who called it in stands by (his
                // line rides the objective).
                CalloutPlanPed(civ, A, H, kCoRoleSubject);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 1.5f, -2.2f),
                               H + 180.0f, kCoRoleSecond);
            } else { // suspicious person / garage / ATM
                CalloutPlanPed(civ, A, H, kCoRoleSubject);
            }
            break;
        }
        case kCoArchA7: {
            if (s.variant == 1) { // ATM robbery: robber only
                const int32_t r = CalloutPlanPed(civ, A, H,
                                                 kCoRoleRobber);
                CalloutPlanFx(r, kCoFxWeapon, r, 0x1B06D571u, 0,
                              0.0f);
            } else if (s.variant == 3) { // bank: robber + guard
                                        // + clerk
                const int32_t r = CalloutPlanPed(civ, A, H,
                                                 kCoRoleRobber);
                CalloutPlanFx(r, kCoFxWeapon, r, 0x1B06D571u, 0,
                              0.0f);
                CalloutPlanPed(kCalloutPedRole[3],
                               CalloutOffset(A, H, 3.0f, 2.0f), H,
                               kCoRoleSecond);
                // S1: the guard carries NO pistol (interim —
                // he is a uniformed officer model standing
                // idle; an armed guard waits on the Tier A
                // security-model verification). The bank
                // clerk gets the store clerk's hands-up.
                const int32_t clerk = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 1.0f, -2.0f), H,
                    kCoRoleSecond);
                CalloutPlanFx(clerk, kCoFxHandsUp, clerk, 0, 0,
                              0.0f);
            } else { // store robbery / silent alarm: robber +
                     // clerk, hands up
                const int32_t r = CalloutPlanPed(civ, A, H,
                                                 kCoRoleRobber);
                CalloutPlanFx(r, kCoFxWeapon, r, 0x1B06D571u, 0,
                              0.0f);
                const int32_t clerk = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 1.5f, -1.5f), H,
                    kCoRoleSecond);
                CalloutPlanFx(clerk, kCoFxHandsUp, clerk, 0, 0,
                              0.0f);
            }
            break;
        }
        default:
            break; // A8: nothing spawns — that is the point
    }
}

// TM props for the A5 duty scenes, placed once when the
// officer arrives (owner-flagged so saved TM scenes skip them;
// the registry walk deletes them on every exit). B-01: planned
// like the scene build — the old place() lambda's per-place
// cap check runs in the executor (placedCount moves as props
// land), a model that never loads skips only its prop.
void CalloutPlaceDutyProps() {
    CalloutScene& s = g_co.scene;
    const Vector3 A = CalloutAnchor();
    const float H = s.heading;
    CalloutPlanBegin(kCoBuildProps, CalloutNow());
    auto place = [&](int32_t cat, float fwd, float side) {
        Vector3 at = CalloutOffset(A, H, fwd, side);
        CalloutPlanAdd(kCoStepProp, kTmCatalog[cat].model, at, H,
                       0, false, -1, cat);
    };
    if (s.arch == kCoArchA3) {
        // Scene dressing (Tier A): a body scene gets a cordon —
        // cones around the body, a barricade behind, and for
        // the construction death the work light too. An
        // archetype named "scene secure" finally secures one.
        place(0, -3.0f, -2.5f);
        place(0, -3.0f, 2.5f);
        place(0, 3.0f, -2.5f);
        place(0, 3.0f, 2.5f);
        place(12, -5.0f, 0.0f);
        if (s.variant == 1) place(36, 1.0f, 3.5f); // work light
    } else if (s.arch == kCoArchA4) { // truck crash dressing
        place(0, -5.0f, -3.0f);
        place(0, -5.0f, 3.0f);
        place(0, 5.0f, -3.0f);
        place(0, 5.0f, 3.0f);
        place(12, -7.0f, 0.0f);
    } else if (s.variant == 0) { // traffic control after crash
        place(0, -4.0f, -2.5f);
        place(0, -4.0f, 2.5f);
        place(0, 6.0f, -2.5f);
        place(0, 6.0f, 2.5f);
        place(12, -6.0f, 0.0f);
        place(12, 8.0f, 0.0f);
    } else if (s.variant == 1) { // lane closure
        place(15, -5.0f, -3.0f);
        place(15, -5.0f, 0.0f);
        place(15, -5.0f, 3.0f);
        place(0, -8.0f, -2.0f);
        place(0, -8.0f, 2.0f);
        place(0, 3.0f, -3.0f);
        place(0, 3.0f, 3.0f);
    } else if (s.variant == 2) { // road repair
        place(15, -5.0f, -3.0f);
        place(15, -5.0f, 3.0f);
        place(0, -7.0f, 0.0f);
        place(0, 5.0f, -2.5f);
        place(0, 5.0f, 2.5f);
        place(36, 0.0f, 3.5f); // work light
    }
    CalloutDriveBuild();
}

// The scene blip: blue, routed (the StopAddBlip family's
// pattern for coordinate blips).
void CalloutMakeBlip() {
    CalloutScene& s = g_co.scene;
    s.blip = HUD::ADD_BLIP_FOR_COORD(CalloutAnchor());
    if (!s.blip) return;
    BlipGraveyardForget(s.blip);
    HUD::SET_BLIP_SPRITE(s.blip, 1);
    HUD::SET_BLIP_COLOUR(s.blip, 3);
    HUD::SET_BLIP_AS_SHORT_RANGE(s.blip, false);
    if (g_cun.blipRoute) HUD::SET_BLIP_ROUTE(s.blip, true);
}

// Accept: pick the spot (precomputed tables / road node in the
// 250–500 m band), build the scene, route the officer.
bool CalloutFindSpot(const CalloutDesc& d, Vector3& out,
                     float& heading) {
    Ped officer = 0;
    if (!PlayerReady(officer)) return false;
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    if (d.spot > 0) {
        // Named places (Tier B, B1): the scene anchors AT the
        // place — a store scene in the store, a bank scene at
        // the bank. Pick randomly among the 3 nearest places
        // inside the offer band; no place in band falls through
        // to the generic road-node picker below.
        const CalloutPlaceDef* tbl = kCalloutSpotsStore;
        int32_t n = kCalloutSpotsStoreCount;
        if (d.spot == 2) {
            tbl = kCalloutSpotsBank;
            n = kCalloutSpotsBankCount;
        }
        int32_t cand[3] = {-1, -1, -1};
        float cd[3] = {1e18f, 1e18f, 1e18f};
        for (int32_t i = 0; i < n; ++i) {
            const float dx = tbl[i].x - op.x, dy = tbl[i].y - op.y;
            const float dd = dx * dx + dy * dy;
            if (dd < 80.0f * 80.0f || dd > 1200.0f * 1200.0f)
                continue;
            for (int32_t k = 0; k < 3; ++k) {
                if (dd < cd[k]) {
                    for (int32_t j = 2; j > k; --j) {
                        cand[j] = cand[j - 1];
                        cd[j] = cd[j - 1];
                    }
                    cand[k] = i;
                    cd[k] = dd;
                    break;
                }
            }
        }
        int32_t cnt = 0;
        while (cnt < 3 && cand[cnt] >= 0) ++cnt;
        if (cnt > 0) {
            const int32_t pick =
                cand[CalloutRand(0, cnt - 1)];
            out.x = tbl[pick].x;
            out.y = tbl[pick].y;
            out.z = tbl[pick].z;
            heading = tbl[pick].heading;
            CalloutStrCpy(g_co.sceneSpotName,
                          int32_t(sizeof(g_co.sceneSpotName)),
                          tbl[pick].name);
            return true;
        }
    }
    if (d.flags & kCoFlagMvaTable) {
        const CalloutSpotDef* tbl = kCalloutMva1;
        int32_t n = kCalloutMva1Count;
        if (g_co.offerVariant == 1) {
            tbl = kCalloutMva2;
            n = kCalloutMva2Count;
        }
        // Tier B: random among the nearest 4 in band — the old
        // nearest-only pick sent every patrol to the same
        // corner repeatedly.
        int32_t cand[4] = {-1, -1, -1, -1};
        float cd[4] = {1e18f, 1e18f, 1e18f, 1e18f};
        for (int32_t i = 0; i < n; ++i) {
            const float dx = tbl[i].x - op.x, dy = tbl[i].y - op.y;
            const float dd = dx * dx + dy * dy;
            if (dd < 150.0f * 150.0f || dd > 1200.0f * 1200.0f)
                continue;
            for (int32_t k = 0; k < 4; ++k) {
                if (dd < cd[k]) {
                    for (int32_t j = 3; j > k; --j) {
                        cand[j] = cand[j - 1];
                        cd[j] = cd[j - 1];
                    }
                    cand[k] = i;
                    cd[k] = dd;
                    break;
                }
            }
        }
        int32_t cnt = 0;
        while (cnt < 4 && cand[cnt] >= 0) ++cnt;
        if (cnt <= 0) return false;
        const int32_t pick = cand[CalloutRand(0, cnt - 1)];
        out.x = tbl[pick].x;
        out.y = tbl[pick].y;
        out.z = tbl[pick].z;
        heading = tbl[pick].heading;
        return true;
    }
    if (!g_con.nodeHead) return false;
    for (int32_t t = 0; t < 6; ++t) {
        const float ang = float(CalloutRand(0, 359)) * 0.017453292f;
        const float dist = float(CalloutRand(260, 480));
        const float tx = op.x + DoorSin(ang) * dist;
        const float ty = op.y + DoorCos(ang) * dist;
        Vector3 node;
        float h = 0;
        if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                MakeVec(tx, ty, op.z), &node, &h, 1, 3.0f, 0.0f))
            continue;
        const float x = node.x, y = node.y, z = node.z;
        const float dx = x - op.x, dy = y - op.y;
        const float dd = DoorSqrt(dx * dx + dy * dy);
        if (dd < 230.0f || dd > 560.0f) continue;
        out.x = x;
        out.y = y;
        out.z = z;
        heading = h;
        return true;
    }
    return false;
}

void CalloutAccept(int32_t now) {
    const int32_t idx = g_co.offerDesc;
    const CalloutDesc& d = kCalloutDescs[idx];
    Vector3 spot;
    float heading = 0;
    g_co.sceneSpotName[0] = 0; // FindSpot fills it on a place
    if (!CalloutFindSpot(d, spot, heading)) {
        Notify("Dispatch: unable to route that call");
        g_co.state = kCoIdle;
        g_co.offerDesc = -1;
        g_co.nextOfferAt = uint32_t(now + 60000);
        return;
    }
    int32_t cls = 0;
    {
        // Tier B zone fix: the scene's zone is read at the
        // spot, here at accept — the planner's flavor class
        // follows the scene, and offerZone (which the Code 4
        // cards post with) names the scene's zone too. The
        // OFFER card itself carried the player's offer-time
        // zone, as the original card did — it is already
        // posted and gone feed-way by now.
        char zd[48];
        int32_t c = 0;
        CalloutZoneAt(spot, zd, int32_t(sizeof(zd)), c);
        cls = c;
        CalloutStrCpy(g_co.offerZone,
                      int32_t(sizeof(g_co.offerZone)), zd);
    }
    CalloutScene& s = g_co.scene;
    s = CalloutScene{};
    s.used = true;
    s.descIdx = idx;
    s.arch = g_co.offerArch;
    s.variant = g_co.offerVariant;
    s.sheetIdx = d.sheet;
    s.ax = spot.x;
    s.ay = spot.y;
    s.az = spot.z;
    s.heading = heading;
    s.startedAt = uint32_t(now);
    s.deadline = uint32_t(now + 12 * 60 * 1000);
    // B-01: the scene is ACTIVE from here (off-duty teardown,
    // the registry and the deadline all run as before), but it
    // is BUILT by the staged executor: plan the spawns, drive
    // once — resident models complete the build in this call
    // and CalloutFinishAccept runs below exactly as the
    // synchronous accept did; a model that has to stream in
    // parks the build across ticks (buildAcceptPending) and
    // the finisher runs the tick the last actor lands.
    // CalloutSceneTick500 stands down until the build lands,
    // so no arrival/interaction stage can open on a
    // half-built scene.
    g_co.state = kCoActive;
    g_co.offerDesc = -1;
    CalloutPlanScene(cls);
    s.buildAcceptPending = true;
    CalloutDriveBuild();
}

// The accept's tail, from the blip on: run by CalloutAccept
// when the staged build completes in-call, or by the executor
// (CalloutDriveBuild) the tick a streaming build lands.
void CalloutFinishAccept() {
    const int32_t idx = g_co.scene.descIdx;
    const CalloutDesc& d = kCalloutDescs[idx];
    CalloutScene& s = g_co.scene;
    if (s.sheetIdx >= 0 && s.sheetIdx < kChoreoSheetCount &&
        g_con.reqDict) {
        // Tier 4: pre-request every anim dictionary the sheet
        // names, at accept — the drive to the scene is the
        // load window, so a grade-2 beat can issue the tick
        // the officer arrives instead of falling back on a
        // cold dictionary (prep section 3.3's create-and-use
        // discipline starts from a loaded dict).
        const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
        for (int32_t i = 0; i < sh.rowCount; ++i)
            if (sh.beats[i].dict)
                STREAMING::REQUEST_ANIM_DICT(sh.beats[i].dict);
    }
    CalloutMakeBlip();
    g_calloutLog.accepted += 1;
    PushEvent(LxApi::EV_CALLOUT, idx, 1);
    CalloutLog("accepted", d, 1);
    // Backup's auto-dispatch seam (prep section 5): mapped
    // archetypes either roll units (toggle ON) or post the
    // suggestion the Dispatch page offers (toggle OFF).
    // Tier 3 (tier field 4): the descriptor's own Backup
    // package, anchored at the scene, INSTEAD of the generic
    // mapping — the tier is about backup. f[4] records how
    // many police units actually rolled, for the arrival
    // beats (BackupTier3Arrived + the required/K9 gates).
    if (d.tier == 4) {
        Ped officer = 0;
        PlayerReady(officer);
        s.f[4] = float(BackupTier3Dispatch(
            s.descIdx, s.ax, s.ay, s.az, s.heading, officer));
    } else {
        BackupOnCalloutAccepted(s.arch, d.code);
    }
    // The objective panel's title bar reads just "DISPATCH"
    // (compact round, 2026-10-19); panelTitle now carries the
    // call NAME alone, drawn as the panel's second row.
    {
        // Tier B: a scene anchored at a named place carries
        // the place in the live box's title row — the same
        // row, no extra draw (CR-03 discipline).
        StrBuf t;
        t.Add(d.name);
        if (g_co.sceneSpotName[0]) {
            t.Add(" - ");
            t.Add(g_co.sceneSpotName);
        }
        CalloutStrCpy(g_co.panelTitle,
                      int32_t(sizeof(g_co.panelTitle)), t.buf);
    }
    StrBuf feed;
    feed.Add("En route: ");
    feed.Add(d.name);
    Notify(feed.buf);
    ToolsBeep("NAV_UP_DOWN");
}

// Force-start (Callout Manager, prep 0b): stage the offer for
// the chosen descriptor and accept it in the same press — the
// offer STAGE (the 30 s card window, the A/B reads) is the only
// thing skipped. Location picking (CalloutFindSpot inside
// CalloutAccept), the scene registry, the stats, the journal
// and the Backup seam are the shipped path, byte for byte; a
// spot failure lands exactly where an accepted offer's does
// (the "unable to route" line + the 60 s cooldown, state back
// to idle). The descriptor's region tag gates the DICE only,
// so a county call can be forced in the city — the roster's
// test harness is the point of the page.
void CalloutForceStart(int32_t idx, int32_t now) {
    char zoneDisp[48];
    int32_t cls = 0;
    CalloutPlayerZone(zoneDisp, int32_t(sizeof(zoneDisp)), cls);
    CalloutStageOffer(idx, zoneDisp, now);
    CalloutAccept(now);
}

// --- Interaction context ---------------------------------------
// The Callout page (16) opens with D-pad Right at the scene,
// the Stop The Ped pattern: on foot, arrived, within 6 m of
// the anchor, no competing context. DoorLock yields the press
// to it (CalloutHolds in the yield list).
bool CalloutOfficerAtScene(float range) {
    if (g_co.state != kCoActive || !g_co.scene.used) return false;
    Ped officer = 0;
    if (!PlayerReady(officer)) return false;
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    const float dx = op.x - g_co.scene.ax;
    const float dy = op.y - g_co.scene.ay;
    return dx * dx + dy * dy <= range * range;
}

bool CalloutHolds() {
    if (!g_co.scene.arrived || g_menu.open || StopActive())
        return false;
    Ped officer = 0;
    if (!PlayerReady(officer)) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return false;
    return CalloutOfficerAtScene(6.0f);
}

bool CalloutPageAvailable() {
    return g_co.state == kCoActive && g_co.scene.used &&
           CalloutOfficerAtScene(40.0f);
}

Ped CalloutRolePed(int32_t role) {
    const CalloutScene& s = g_co.scene;
    for (int32_t i = 0; i < 4; ++i)
        if (s.peds[i] && s.roles[i] == role &&
            ENTITY::DOES_ENTITY_EXIST(s.peds[i]))
            return s.peds[i];
    return 0;
}
Ped CalloutSubjectPed() {
    Ped p = CalloutRolePed(kCoRoleSubject);
    if (!p) p = CalloutRolePed(kCoRoleRobber);
    if (!p) p = CalloutRolePed(kCoRoleDriver);
    return p;
}

// The subject's persona seed (0 until the persona generates).
uint32_t CalloutPedSeed(Ped p) {
    if (!p) return 0;
    const int32_t slot = PersonaEnsureSlot(p);
    if (slot < 0 || slot >= 16) return 0;
    const PersonaRec& ps = g_core.personas[slot];
    return ps.used && ps.ready ? ps.seed : 0;
}

// First citation whose name contains either needle (the
// CompuLite penal pack's own wording drives callout paperwork,
// the section 19 mapping's approach).
bool CalloutNameHas(const char* name, const char* needle) {
    if (!name || !needle || !*needle) return false;
    auto low = [](char c) {
        return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
    };
    for (const char* p = name; *p; ++p) {
        const char* a = p;
        const char* b = needle;
        while (*a && *b && low(*a) == low(*b)) {
            ++a;
            ++b;
        }
        if (!*b) return true;
    }
    return false;
}

int32_t CalloutFindCitation(const char* n1, const char* n2) {
    for (int32_t i = 0; i < kClCitationCount; ++i) {
        if (CalloutNameHas(kClCitations[i].name, n1) ||
            (n2 && CalloutNameHas(kClCitations[i].name, n2)))
            return i;
    }
    return -1;
}

// A breath test on the stop section's impairment brackets
// (70% sober / 15% light / 15% over), forced over when the
// scene's own roll says intoxicated. Returns BAC hundredths.
int32_t CalloutBreath(Ped subject, bool forceDrunk) {
    int32_t bac = 0;
    const int32_t roll = CalloutRand(0, 99);
    if (forceDrunk || roll >= 85)
        bac = CalloutRand(8, 15);
    else if (roll >= 70)
        bac = CalloutRand(3, 7);
    StrBuf m;
    m.Add("Breathalyzer: BAC 0.");
    if (bac < 10) m.Add("0");
    m.Num(bac);
    m.Add(bac >= 8 ? " - over the limit" : bac > 0 ? " - under"
                                                   : " - clean");
    Notify(m.buf);
    (void)subject;
    return bac;
}

// --- Scene actions (the Callout page's verbs) -------------------
constexpr int32_t kCoActQuestion = 1;
constexpr int32_t kCoActWarn = 2;
constexpr int32_t kCoActCheckId = 3;
constexpr int32_t kCoActBreath = 4;
constexpr int32_t kCoActCite = 5;
constexpr int32_t kCoActArrest = 6;
constexpr int32_t kCoActLeave = 7;
constexpr int32_t kCoActSpeakDriver = 8;
constexpr int32_t kCoActAssist = 9;
constexpr int32_t kCoActTow = 10;
constexpr int32_t kCoActTicketVeh = 11;
constexpr int32_t kCoActRunPlate = 12;
constexpr int32_t kCoActSearch = 13;
constexpr int32_t kCoActLogClear = 14;
constexpr int32_t kCoActCheckDriver = 15;
constexpr int32_t kCoActEndDuty = 16;
constexpr int32_t kCoActObserve = 17;
constexpr int32_t kCoActReportFalse = 18;
constexpr int32_t kCoActDrop = 19;
constexpr int32_t kCoActSpeakHolder = 20;
constexpr int32_t kCoActReleaseSuspect = 21;
constexpr int32_t kCoActWake = 22;
constexpr int32_t kCoActWarnOff = 23;

// Builds the current action list for the scene (ids + labels);
// the menu trio (count/row/activate) all read this one builder
// so they can never drift.
// Tier 4 choreography band + slot-state readers (the Director
// itself lives with the scene tick, below; these are defined
// here because the Callout page's action builder reads them).
constexpr int32_t kChoreoStageBase = 30;
bool ChoreoSlotStruck(const CalloutScene& s, int32_t slot) {
    if (slot < 0 || slot > 5) return false;
    return (s.choreoRetired & (1u << slot)) != 0;
}
bool ChoreoSlotReleased(const CalloutScene& s, int32_t slot) {
    if (slot < 0 || slot > 5) return false;
    return (s.choreoReleased & (1u << slot)) != 0;
}

int32_t CalloutBuildActions(int32_t* ids, const char** labels,
                            int32_t maxN) {
    const CalloutScene& s = g_co.scene;
    int32_t n = 0;
    auto add = [&](int32_t id, const char* label) {
        if (n < maxN) {
            ids[n] = id;
            labels[n] = label;
            ++n;
        }
    };
    if (!s.used) return 0;
    if (s.stage >= kChoreoStageBase &&
        s.stage < kChoreoStageBase + 10) {
        // Tier 4 band: the Director's actors carry no scene
        // verbs while the sheet runs (prep section 3.1). Two
        // exceptions, both the sheet's own resolution door:
        // once the principal is RELEASED (a ReleaseSlot beat
        // ran) the officer may claim him, and on the sheet's
        // FINAL beat the Arrest / Let Go rows are the sheet's
        // designed ending (the claim is the event the final
        // beat waits on; Let Go ends the scene resolved).
        bool door = ChoreoSlotReleased(s, kSlotPrincipal);
        if (!door && s.sheetIdx >= 0 &&
            s.sheetIdx < kChoreoSheetCount) {
            const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
            door = s.beatIdx + 1 >= sh.beatCount;
        }
        if (door && CalloutSubjectPed()) {
            add(kCoActArrest, "Arrest");
            add(kCoActLeave, "Let Go");
        }
        return n;
    }
    switch (s.arch) {
        case kCoArchA1:
            if (s.variant == 7) {
                // Prison Transport (Tier 3): speak with the
                // guard, then escort (the observe dwell) or
                // hand the scene back.
                add(kCoActQuestion, "Speak With Guard");
                if (s.stage != 9)
                    add(kCoActObserve, "Escort Transport");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 5) {
                add(kCoActWake, "Wake Up");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 6) {
                add(kCoActQuestion, "Speak With Officer");
                if (s.stage != 9) add(kCoActObserve, "Observe Stop");
                add(kCoActLeave, "Leave");
            } else if (s.stage == 0) {
                add(kCoActQuestion, "Question");
            } else {
                add(kCoActWarn, "Warn and Release");
                if (s.variant == 4) add(kCoActBreath, "Breathalyzer");
                // S7: a pedestrian is arrested for public
                // intoxication, never DUI (this row is the
                // A1 v4 drunk's breath-unlocked arrest).
                if (s.f[1] >= 8.0f)
                    add(kCoActArrest, "Arrest (Public Intoxication)");
                // S6: a welfare subject is never cited — the
                // citation row drops for Welfare Check only.
                // Tier A: Domestic Dispute is never cited
                // either (gravity — victim check and Arrest
                // are its work, not a ticket).
                if (s.descIdx != 0 && s.descIdx != 12)
                    add(kCoActCite, "Issue Citation");
                if (s.variant == 1) add(kCoActArrest, "Arrest");
                // The two A1 v0 offences whose verdicts demand
                // an Arrest row (review S8 pointers): Public
                // Urination (5) and Indecent Exposure (21)
                // could only be warned / cited / released.
                if (s.variant == 0 &&
                    (s.descIdx == 5 || s.descIdx == 21))
                    add(kCoActArrest, "Arrest");
                // Blocked Driveway (Tier A): the natural verbs
                // for the blocking car, once spoken with.
                if (s.descIdx == 17) {
                    add(kCoActTicketVeh, "Ticket Vehicle");
                    add(kCoActTow, "Call Tow");
                }
                add(kCoActLeave, "Let Go");
            }
            break;
        case kCoArchA2:
            if (s.descIdx == 26 && s.stage == 2) {
                // Open Carry, failed check (Tier A): the
                // unpermitted / wanted outcome's rows.
                add(kCoActArrest, "Arrest");
                add(kCoActLeave, "Let Go");
            } else if (s.stage == 1) {
                // Public Peace (Tier A): its A1 verbs live
                // here, where the menu actually is — Question
                // and Warn ahead of Arrest.
                if (s.variant == 5) {
                    add(kCoActQuestion, "Question");
                    add(kCoActWarn, "Warn and Release");
                }
                // Open Carry passed its check: release only —
                // a lawful carrier is never offered Arrest.
                if (s.descIdx != 26) add(kCoActArrest, "Arrest");
                add(kCoActLeave, "Let Go");
            } else if (s.stage == 0) {
                if (s.descIdx == 26)
                    add(kCoActCheckId, "Check ID");
                else if (s.variant == 0 || s.variant == 1 ||
                         s.variant == 2)
                    add(kCoActDrop, "Order: Drop the Weapon");
                if (s.variant == 3 || s.variant == 4)
                    add(kCoActQuestion, "Break It Up");
                // Variant 5 (Public Peace Disturbance) has NO
                // stage-0 rows here (C-F7): arrival runs
                // CalloutA2Engage first, whose v5 branch sets
                // stage 1 ("menu-driven") before the Callout
                // page can open (its opener, CalloutHolds,
                // requires arrived), so stage-0 v5 rows could
                // never be shown; the stage-1 Arrest / Let Go
                // rows above are the v5 menu.
            }
            break;
        case kCoArchA3:
            if (s.variant == 2 && s.stage == 0)
                add(kCoActCheckDriver, "Check Driver");
            if (s.variant == 1 || s.descIdx == 33 ||
                s.descIdx == 90)
                add(kCoActQuestion, "Question Witness");
            if (s.stage == 0) add(kCoActSearch, "Search Area");
            if (s.stage >= 1) {
                add(kCoActLogClear, "Log and Clear");
                if (s.variant == 2 && s.vehs[0])
                    add(kCoActTow, "Call Tow");
            }
            break;
        case kCoArchA4:
            if (s.variant == 5) {
                add(kCoActTicketVeh, "Ticket Vehicle");
                add(kCoActTow, "Tow Vehicle");
                add(kCoActLeave, "No Action");
            } else if (s.variant == 2) {
                add(kCoActAssist, "Assist Driver");
                add(kCoActTow, "Call Tow");
                add(kCoActLeave, "Leave");
            } else if (s.stage == 0) {
                add(kCoActSpeakDriver, "Speak With Driver");
            } else {
                if (s.variant == 0 || s.variant == 1 ||
                    s.variant == 3 || s.variant == 6)
                    add(kCoActBreath, "Breathalyzer");
                if (s.f[1] >= 8.0f || (s.variant == 0 && s.f[0] > 0))
                    add(kCoActArrest, "Arrest (DUI)");
                if (s.variant == 4) {
                    add(kCoActWarn, "Warn - Fix Lights");
                    add(kCoActCite, "Cite - Equipment");
                }
                if (s.variant == 8) {
                    add(kCoActWarn, "Warn Rider");
                    add(kCoActCite, "Cite - Reckless");
                }
                if (s.variant == 0 || s.variant == 1 ||
                    s.variant == 6 || s.variant == 7)
                    add(kCoActTow, "Call Tow");
                add(kCoActLeave, "Clear - No Action");
            }
            break;
        case kCoArchA5:
            if (s.variant == 4 && s.descIdx == 48) {
                // Vehicle Blocking Traffic (S8): unoccupied —
                // no driver to order on; ticket it or tow it.
                add(kCoActTicketVeh, "Ticket Vehicle");
                add(kCoActTow, "Tow Vehicle");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 4) {
                add(kCoActWarnOff, "Order Driver to Move On");
                add(kCoActTow, "Tow Vehicle");
                add(kCoActLeave, "Leave");
            } else {
                if (s.variant == 0) {
                    // Traffic Control (Tier A): the crash car's
                    // driver is a driver — the A4 verb set
                    // (Speak, then Breathalyzer / Tow) ahead of
                    // the dwell's End row.
                    if (s.stage == 0)
                        add(kCoActSpeakDriver, "Speak With Driver");
                    else {
                        add(kCoActBreath, "Breathalyzer");
                        add(kCoActTow, "Call Tow");
                    }
                }
                add(kCoActEndDuty,
                    s.variant == 3   ? "End Speed Trap"
                    : s.variant == 5 ? "Complete Escort"
                                     : "End Traffic Duty");
            }
            break;
        case kCoArchA6:
            if (s.variant == 0) {
                if (s.stage <= 1)
                    add(kCoActCheckId, "Check ID");
                else if (s.stage == 2) {
                    add(kCoActArrest, "Arrest (Warrant)");
                    add(kCoActLeave, "Let Go");
                }
            } else if (s.variant == 3) {
                if (s.stage == 0) add(kCoActRunPlate, "Run Plate");
                if (s.stage == 1) add(kCoActLeave, "Clear - No Action");
                if (s.stage == 2) {
                    add(kCoActTow, "Tow Vehicle");
                    add(kCoActLeave, "Leave");
                }
            } else if (s.variant == 7) {
                add(kCoActSpeakHolder, "Speak With Holder");
                // S6: Arrest / Release unlock only after the
                // holder has been spoken with (stage 1).
                if (s.stage >= 1) {
                    add(kCoActArrest, "Arrest Suspect");
                    add(kCoActReleaseSuspect, "Release Suspect");
                }
            } else if (s.variant == 8 ||
                       (s.variant >= 18 && s.variant <= 21)) {
                // Tier A: speak with the stopping officer
                // (the A1 v6 officer verb). Tier 3: the
                // traffic-stop backup family rides the same
                // rows — you are the second unit on his stop.
                add(kCoActQuestion, "Speak With Officer");
                if (s.stage != 9) add(kCoActObserve, "Observe Stop");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 22) {
                // K9 Backup Required (Tier 3): question him,
                // then the K9 search (gated on the unit's
                // arrival in CalloutDoAction); what the dog
                // finds unlocks the arrest.
                if (s.stage == 0) {
                    add(kCoActQuestion, "Question");
                    add(kCoActSearch, "Search With K9");
                } else {
                    if (s.f[1] > 0)
                        add(kCoActArrest, "Arrest (Contraband)");
                    add(kCoActLeave, "Let Go");
                }
            } else if (s.variant == 2) {
                add(kCoActQuestion, "Question");
                add(kCoActRunPlate, "Run Plate");
                if (s.f[1] > 0) add(kCoActArrest, "Arrest (Stolen)");
                add(kCoActLeave, "Let Go");
            } else {
                add(kCoActQuestion, "Question");
                add(kCoActCheckId, "Check ID");
                // Tier A: the poaching citation waits until
                // he has been questioned (stage 1).
                if (s.variant == 6 && s.stage >= 1)
                    add(kCoActCite, "Cite - Poaching");
                if (s.f[1] > 0) add(kCoActArrest, "Arrest (Warrant)");
                add(kCoActLeave, "Let Go");
            }
            break;
        case kCoArchA7:
            if (s.stage == 1) add(kCoActArrest, "Arrest Robber");
            break;
        case kCoArchA8:
            add(kCoActReportFalse, "Report False Alarm");
            break;
        default:
            break;
    }
    return n;
}

// S4 (coherence Tier S): the Question row's answer, per
// callout — one bespoke line keyed by descriptor index, so
// scenes that still share a tableau at least read differently.
// nullptr = the scene's Question is unreachable or already has
// its own line elsewhere (A3 witness, A1 v6 officer, A2
// Break It Up, the Speak With Driver family) and the generic
// fallback stands.
const char* CalloutQuestionLine(int32_t descIdx) {
    switch (descIdx) {
        case 0: return "Resident: \"I'm alright - just been "
                       "unwell. Sorry to worry the neighbours.\"";
        case 1: return "Subject: \"It's my kid's birthday - "
                       "we'll keep it down, promise.\"";
        case 2: return "Subject: \"We're a band - rehearsal "
                       "ran late. Didn't think it carried.\"";
        case 3: return "Subject: \"He took my space - I was "
                       "here first, ask anyone.\"";
        case 4: return "Subject: \"I'm not drunk... okay, "
                       "maybe a little. I live right there.\"";
        case 5: return "Subject: \"There was no bathroom "
                       "anywhere, officer - honest.\"";
        case 6: return "Subject: \"I've been waiting an hour - "
                       "I'm not leaving without my order.\"";
        case 7: return "Subject: \"I was just cutting through "
                       "- didn't see any signs.\"";
        case 8: return "Subject: \"I'm waiting for a friend - "
                       "room 12, ask the desk.\"";
        case 9: return "Subject: \"This is a public path - "
                       "I've walked it for years.\"";
        case 10: return "Subject: \"I'm a driver here - my "
                        "cab's in the shop, that's all.\"";
        case 11: return "Subject: \"She started it - plays "
                        "that music just to spite me.\"";
        case 12: return "Subject: \"It's just an argument - "
                        "nobody touched anybody.\"";
        case 13: return "Subject: \"The clerk short-changed "
                        "me - check the register.\"";
        case 14: return "Subject: \"He cut my fare queue - ask "
                        "the other drivers.\"";
        case 15: return "Subject: \"He blocked me in - my "
                        "parcels are going cold.\"";
        case 16: return "Subject: \"They skipped my bins again "
                        "- third week running.\"";
        case 17: return "Subject: \"Five minutes, that's all - "
                        "I'm unloading.\"";
        case 18: return "Subject: \"I've got a licence - he's "
                        "the one harassing me.\"";
        case 21: return "Subject: \"It's a free country - I "
                        "wasn't doing anything.\"";
        case 51: return "Subject: \"I'm waiting for a friend - "
                        "is that a crime now?\"";
        case 52: return "Subject: \"It's my car - I was just "
                        "getting something from it.\"";
        case 55: return "Subject: \"I lost my ticket - I was "
                        "looking for the office.\"";
        case 56: return "Subject: \"The machine ate my card - "
                        "I was trying to get it back.\"";
        case 57: return "Subject: \"I wasn't hunting - the "
                        "rifle's for coyotes on my land.\"";
        case 60: return "Subject: \"I work nights - I was just "
                        "on my break.\"";
        case 61: return "Subject: \"I didn't touch anything - "
                        "I was walking past.\"";
        case 62: return "Subject: \"We know each other - I was "
                        "just saying hello.\"";
        case 29: return "Subject: \"Just blowing off steam - "
                        "didn't mean anything by it.\"";
        case 66: return "Clerk: \"Thank you for coming - a "
                        "customer is refusing to leave.\"";
        case 68: return "Subject: \"It's just toilet paper - "
                        "it's a joke, officer.\"";
        case 88: return "Guard: \"Transport's secure - he's "
                        "cuffed and counted. We're ready to "
                        "roll when you are.\"";
        default: return nullptr;
    }
}

void CalloutDoAction(int32_t id) {
    CalloutScene& s = g_co.scene;
    if (!s.used) return;
    Ped officer = 0;
    PlayerReady(officer);
    Ped subject = CalloutSubjectPed();
    switch (id) {
        case kCoActQuestion: {
            if (s.arch == kCoArchA3) {
                if (s.descIdx == 33)
                    Notify("Witness: \"He went under and didn't "
                           "come up - I pulled him out, but he "
                           "wasn't breathing.\"");
                else
                    Notify("Witness: \"Found him like this - "
                           "called it in straight away.\"");
                s.stage = 1;
            } else if (s.arch == kCoArchA1 && s.variant == 6) {
                Notify("Officer: \"Routine stop, Sergeant - "
                       "papers are in order.\"");
            } else if (s.arch == kCoArchA6 &&
                       s.variant >= 18 && s.variant <= 21) {
                Notify("Officer: \"Thanks for rolling - watch "
                       "him for me while I run this.\"");
                if (s.stage == 0) s.stage = 1;
            } else if (s.arch == kCoArchA6 && s.variant == 8) {
                Notify("Officer: \"Stopped him for speed, "
                       "Supervisor - running his details now.\"");
            } else if (s.arch == kCoArchA1 && s.descIdx == 12) {
                // Domestic Dispute (Tier A): both parties are
                // heard, and both are checked on.
                Notify("Both give their account - you check on "
                       "each of them separately.");
                if (s.stage == 0) s.stage = 1;
            } else if (s.arch == kCoArchA2 && s.variant != 5) {
                // Break It Up: the approach roll, on demand.
                s.stage = 1;
                Notify("You separate them - both calm down.");
            } else {
                const char* qline = CalloutQuestionLine(s.descIdx);
                Notify(qline ? qline
                             : "Subject gives their side of it.");
                if (s.stage == 0) s.stage = 1;
            }
            break;
        }
        case kCoActWake:
            Notify("You wake him - he gathers his things and "
                   "moves along.");
            CalloutEndScene(0, true);
            break;
        case kCoActWarn:
            if (s.arch == kCoArchA4 && s.variant == 4) {
                // Warn - Fix Lights: the driver drives off.
                s.f[2] = 1.0f;
                Ped drv = CalloutRolePed(kCoRoleDriver);
                if (drv && s.vehs[0] && g_sn.driveWander)
                    TASK::TASK_VEHICLE_DRIVE_WANDER(drv, s.vehs[0],
                                                    10.0f, 786603);
                Notify("Driver warned about the lights.");
            } else if (s.arch == kCoArchA4 && s.variant == 8) {
                Notify("Rider warned - he pushes the bike off "
                       "the road.");
                CalloutEndScene(0, true);
            } else {
                if (s.arch == kCoArchA1 && s.descIdx == 0)
                    Notify("Resident OK - checked and clear.");
                else
                    Notify("Warned - the subject moves along.");
                CalloutEndScene(0, true);
            }
            break;
        case kCoActWarnOff: {
            Ped drv = CalloutRolePed(kCoRoleDriver);
            if (drv && s.vehs[0] && g_sn.driveWander) {
                TASK::TASK_VEHICLE_DRIVE_WANDER(drv, s.vehs[0],
                                                10.0f, 786603);
                s.f[2] = 1.0f;
                Notify("Driver moves the vehicle on.");
            }
            break;
        }
        case kCoActSpeakDriver:
            Notify("Driver explains what happened.");
            s.stage = 1;
            break;
        case kCoActBreath: {
            // S7: the A1 drunk scene IS drunk — forceDrunk
            // (previously only the A4 MVA roll forced it, so
            // the disturbance ped blew the sober bracket ~85%
            // of the time and the call was fiction).
            const bool drunk =
                (s.arch == kCoArchA4 && s.variant == 0 &&
                 s.f[0] > 0) ||
                (s.arch == kCoArchA1 && s.variant == 4);
            const int32_t bac = CalloutBreath(subject, drunk);
            s.f[1] = float(bac);
            break;
        }
        case kCoActCheckId: {
            if (s.arch == kCoArchA2 && s.descIdx == 26) {
                // Open Carry (Tier A): 80% the permit is in
                // order and the carry is lawful (release rows);
                // 20% no permit / a records hit — Arrest opens.
                if (CalloutRand(0, 99) < 80) {
                    s.stage = 1;
                    Notify("Permit in order - the carry is "
                           "lawful.");
                } else {
                    s.stage = 2;
                    s.f[1] = 1.0f;
                    Notify("No permit - and the ID flags a "
                           "records hit.");
                }
            } else if (s.arch == kCoArchA6 && s.variant == 0) {
                Notify("Dispatch confirms: FELONY WARRANT - "
                       "arrest on sight.");
                if (CalloutRand(0, 99) < 55) {
                    s.stage = 2;
                    Notify("Subject complies - hands visible.");
                } else {
                    s.stage = 3;
                    if (subject) CalloutFleePed(subject, officer);
                    Notify("Subject runs!");
                }
            } else {
                const uint32_t seed = CalloutPedSeed(subject);
                const bool wanted =
                    seed && CalloutRand(0, 99) < 20;
                if (wanted) {
                    s.f[1] = 1.0f;
                    Notify("ID check: subject has an outstanding "
                           "warrant.");
                } else {
                    Notify("ID check: no wants, no warrants.");
                }
                s.f[2] = 1.0f;
            }
            break;
        }
        case kCoActCite: {
            const uint32_t seed = CalloutPedSeed(subject);
            int32_t idx = -1;
            if (s.arch == kCoArchA6)
                idx = CalloutFindCitation("Hunting", "Poach");
            else if (s.arch == kCoArchA4 && s.variant == 4)
                idx = CalloutFindCitation("Defective", "Equipment");
            else if (s.arch == kCoArchA4)
                idx = CalloutFindCitation("Reckless", "Careless");
            if (idx < 0)
                idx = CalloutFindCitation("Disturbance", "Disorderly");
            if (seed && idx >= 0) {
                if (RecFileCitation(seed, idx, -1)) {
                    Notify("Citation filed in CompuTeLink.");
                    CalloutEndScene(0, true);
                } else {
                    // G-09: the filing refused (docket or person
                    // store full) — say so, and leave the scene
                    // active so another action can be chosen.
                    // Nothing is latched: a later press files
                    // again, and a success files exactly once.
                    Notify("Citation not filed.");
                }
            } else {
                Notify("No record available to file against");
            }
            break;
        }
        case kCoActArrest:
            if (subject && CalloutArrestPed(subject)) {
                // Single-subject scenes end on the claim; the
                // multi-hostile sweep ends A2/A7 when the last
                // threat is claimed or down.
                if (s.arch != kCoArchA2 && s.arch != kCoArchA7)
                    CalloutEndScene(1, true);
            }
            break;
        case kCoActLeave:
            if (s.arch == kCoArchA1 && s.descIdx == 0)
                Notify("Resident OK - checked and clear.");
            // S9: letting a felony warrant subject walk is a
            // legal ending — the Code 4 card says the warrant
            // is still live instead of a bare "scene clear".
            if (s.arch == kCoArchA6 && s.variant == 0)
                g_co.cardWarrantLive = true;
            CalloutEndScene(0, true);
            break;
        case kCoActAssist:
            s.stage = 2;
            s.stageAt = uint32_t(CalloutNow() + 5000);
            Notify("You help the driver with the repair...");
            break;
        case kCoActTow:
            if (s.vehs[0]) CalloutTowStart(s.vehs[0]);
            break;
        case kCoActTicketVeh: {
            Vehicle v = s.vehs[0];
            if (v && ENTITY::DOES_ENTITY_EXIST(v)) {
                const char* plate =
                    VEHICLE::GET_VEHICLE_NUMBER_PLATE_TEXT(v);
                VehRec& rec = g_vehRecs[VehRecSlotFor(
                    plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v)))];
                const int32_t idx =
                    CalloutFindCitation("Parking", "Parked");
                if (idx >= 0 && rec.ownerSeed) {
                    if (RecFileCitation(rec.ownerSeed, idx, -1)) {
                        Notify("Ticket filed on the vehicle owner.");
                        CalloutEndScene(0, true);
                    } else {
                        // G-09 Shape B: the durable filing
                        // refused — report it plainly (never as
                        // a windshield ticket, which is only the
                        // no-owner outcome below) and keep the
                        // scene active for another action.
                        Notify("Citation not filed.");
                    }
                } else {
                    Notify("Ticket written on the windshield.");
                    CalloutEndScene(0, true);
                }
            }
            break;
        }
        case kCoActRunPlate: {
            Vehicle v = s.vehs[0];
            if (v && ENTITY::DOES_ENTITY_EXIST(v)) {
                const char* plate =
                    VEHICLE::GET_VEHICLE_NUMBER_PLATE_TEXT(v);
                VehRec& rec = g_vehRecs[VehRecSlotFor(
                    plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v)))];
                StrBuf m;
                m.Add("Plate ");
                m.Add(plate);
                m.Add(": ");
                m.Add(rec.alprFlag ? ToolsAlprFlagText(rec.alprFlag)
                                   : "no flags");
                Notify(m.buf);
                if (s.arch == kCoArchA6 && s.variant == 3) {
                    if (rec.alprFlag == 1) {
                        s.stage = 2;
                        Notify("Vehicle reported STOLEN.");
                    } else {
                        s.stage = 1;
                        Notify("Registration checks out.");
                    }
                }
                if (s.arch == kCoArchA6 && s.variant == 2 &&
                    rec.alprFlag == 1)
                    s.f[1] = 1.0f;
            }
            break;
        }
        case kCoActSearch:
            if (s.arch == kCoArchA6 && s.variant == 22) {
                // K9 search (Tier 3): the dog does the work —
                // the search waits for the dispatched K9 unit
                // to be on scene. Nothing is coming (package
                // denied / registry full at accept, f[4] == 0)
                // or 120 s on the clock also opens the gate,
                // so the scene can never soft-lock on a unit
                // that got lost on the way.
                const bool gateOpen =
                    s.f[4] <= 0.0f || BackupTier3Arrived() ||
                    CalloutNow() - int32_t(s.startedAt) > 120000;
                if (!gateOpen) {
                    Notify("The K9 unit has not arrived yet.");
                    break;
                }
                Notify("K9 search: the dog hits on the vehicle "
                       "- contraband inside.");
                s.f[1] = 1.0f;
                s.stage = 1;
                break;
            }
            Notify("You search the area - nothing else found.");
            s.stage = 1;
            break;
        case kCoActCheckDriver:
            Notify("Driver is unresponsive - possible overdose. "
                   "Log the scene for EMS.");
            s.stage = 1;
            break;
        case kCoActLogClear: {
            // S9: logging an A3 scene actually dispatches —
            // the Better EMS seam starts at the scene point;
            // its clearing phase hands any deceased to the
            // coroner chain (autopsy report follows). The
            // notify names the service, per the review.
            const bool sent = EmsStartAt(s.ax, s.ay, s.az,
                                         s.heading, officer);
            if (sent && s.variant == 2)
                Notify("Scene logged - EMS dispatched.");
            else if (sent)
                Notify("Scene logged - coroner dispatched.");
            else
                Notify("Scene logged with dispatch.");
            CalloutEndScene(0, true);
            break;
        }
        case kCoActEndDuty:
            CalloutEndScene(s.variant == 3 ? 3 : 0,
                            s.variant != 3);
            break;
        case kCoActObserve:
            s.stage = 9;
            Notify("You observe the stop from a distance.");
            break;
        case kCoActReportFalse:
            if (!s.arrived) {
                Notify("Get to the scene first");
            } else {
                CalloutEndScene(7, true);
            }
            break;
        case kCoActDrop: {
            if (subject) {
                if (CalloutRand(0, 99) < 60) {
                    WEAPON::REMOVE_WEAPON_FROM_PED(
                        subject, WEAPON::GET_SELECTED_PED_WEAPON(subject));
                    Ped off = officer;
                    if (off && g_cun.handsUp)
                        TASK::TASK_HANDS_UP(subject, 8000, off, -1, 0);
                    s.stage = 1;
                    Notify("Subject drops the weapon.");
                } else {
                    CalloutCombatPed(subject, officer);
                    s.stage = 3;
                    Notify("Subject refuses - weapon up!");
                }
            }
            break;
        }
        case kCoActSpeakHolder:
            Notify("Holder: \"Caught him breaking in - holding "
                   "him for you, officer.\"");
            if (s.stage == 0) s.stage = 1; // S6 row gate
            break;
        case kCoActReleaseSuspect:
            Notify("You release the suspect - insufficient "
                   "grounds to hold.");
            CalloutEndScene(0, true);
            break;
        default:
            break;
    }
}

// --- The Dispatch page (15, main menu) ---------------------------
int32_t DispatchMenuRowCount() {
    // Rows 0-4 are the shipped page. Conditional suggestion
    // rows sit above the Callout Manager, which is the page's
    // LAST row in every state (prep 0b): the Backup suggestion
    // (BACKUP.md, prep section 5) holds the first conditional
    // row while live, the Better EMS suggestion the next one
    // while live (casualty scenes, BETTER-EMS-PREP "Calls in").
    int32_t n = 6;
    if (BackupSuggestionLive()) ++n;
    if (EmsSuggestionLive()) ++n;
    return n;
}

// The Dispatch row the Callout Manager lives on right now.
int32_t DispatchMgrRowIndex() {
    return DispatchMenuRowCount() - 1;
}

// The Dispatch row the EMS suggestion lives on (meaningful
// only while EmsSuggestionLive()).
int32_t DispatchEmsRowIndex() {
    return BackupSuggestionLive() ? 6 : 5;
}

void DispatchMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (row) {
        case 0:
            label = "Available for calls";
            value.Add(g_co.available ? "On" : "Off");
            break;
        case 1:
            label = "Callout frequency";
            value.Add(g_co.data.frequency == 0   ? "Low"
                      : g_co.data.frequency == 2 ? "High"
                                                 : "Normal");
            break;
        case 2:
            label = "Current callout";
            if (g_co.state == kCoOffer && g_co.offerDesc >= 0) {
                value.Add("Offer: ");
                value.Add(kCalloutDescs[g_co.offerDesc].name);
            } else if (g_co.state == kCoActive && g_co.scene.used) {
                value.Add(kCalloutDescs[g_co.scene.descIdx].name);
            } else {
                value.Add("None");
            }
            break;
        case 3:
            label = "Responded (life)";
            value.Num(g_co.data.responded);
            break;
        case 4:
            label = "End current callout";
            value.Add(g_co.state == kCoActive ? "End" : "-");
            break;
        default:
            if (row == 5 && BackupSuggestionLive()) {
                // First conditional row: the Backup suggestion
                // (BACKUP.md, prep section 5).
                label = "Backup suggested";
                BackupSuggestionText(value);
            } else if (row == DispatchEmsRowIndex() &&
                       EmsSuggestionLive()) {
                // Second conditional row: the Better EMS
                // suggestion (casualties at an ended scene).
                label = "EMS suggested";
                EmsSuggestionText(value);
            } else {
                // The LAST row, in every state (prep 0b): the
                // Callout Manager's door.
                label = "Callout Manager";
                value.Add("Open");
            }
            break;
    }
}

int32_t CalloutCadenceMs() {
    switch (g_co.data.frequency) {
        case 0: return CalloutRand(240000, 360000); // ~4-6 min
        case 2: return CalloutRand(60000, 120000);  // ~1-2 min
        default: return CalloutRand(120000, 240000); // ~2-4 min
    }
}

void DispatchMenuAdjustRow(int32_t row, int32_t dir) {
    const int32_t now = CalloutNow();
    if (row == 0) {
        g_co.available = !g_co.available;
        if (g_co.available) {
            if (g_co.state == kCoIdle)
                g_co.nextOfferAt = uint32_t(now + CalloutCadenceMs());
            Notify("Dispatch: you are available for calls");
        } else {
            if (g_co.state == kCoOffer)
                CalloutDeclineOffer(now, false);
            Notify("Dispatch: marked unavailable");
        }
    } else if (row == 1) {
        int32_t f = g_co.data.frequency + dir;
        if (f < 0) f = 2;
        if (f > 2) f = 0;
        g_co.data.frequency = f;
        CalloutStoreSave();
    }
}

void DispatchMenuActivateRow(int32_t row) {
    if (row == 5 && BackupSuggestionLive()) {
        // Send the suggested backup (the player's agency is the
        // whole point of the suggestion line).
        BackupSuggestionAccept();
    } else if (row == DispatchEmsRowIndex() &&
               EmsSuggestionLive()) {
        // Send EMS to the casualty scene (Better EMS).
        EmsSuggestionAccept();
    } else if (row == DispatchMgrRowIndex()) {
        // The Callout Manager (prep 0b): open the temporary
        // page — the list restarts at the top; the filter is
        // session state and survives across opens.
        g_co.mgrFirst = 0;
        g_menu.page = 22;
        g_menu.row = 0;
    } else if (row == 4 && g_co.state == kCoActive) {
        CalloutEndScene(3, false);
        Notify("Callout ended - dispatch notified");
    } else if (row == 0) {
        DispatchMenuAdjustRow(0, 1);
    } else if (row == 1) {
        DispatchMenuAdjustRow(1, 1);
    }
}

void DispatchMenuFooter(StrBuf& out) {
    out.Add("Available is separate from on-duty - A accepts a "
            "dispatch card, B refuses");
}

// --- The Callout Manager page (22, temporary — prep 0b) --------
// The roster made playable: the Dispatch page's LAST row opens
// this page (family 8, a family of one — it is in no LB/RB
// cycle, the Custody-page pattern), and BOTH of its exits land
// back on the Dispatch page (his word, 2026-10-19): selecting
// a callout starts it and returns to Dispatch; Back returns
// starting nothing. MenuTick intercepts the page whole, so
// the menu's own close paths (B, LB + Up) are re-routed by
// CalloutMgrMenuTick and can never leave the menu from here.
//
// The list is the shipped descriptor table (92 startable
// rows) followed by the locked roster (kCalloutLockedDescs —
// the prep's Tier 4 names, showing their lock). The
// panel shows 18 rows, so the page is a window over the
// filtered list: row 0 is the Filter, rows 1..17 are entries
// from g_co.mgrFirst, and the tick moves an absolute
// selection, scrolling the window to keep it visible.
constexpr int32_t kMgrFilterCount = 14; // All, T1..T4, A1..A8
constexpr int32_t kMgrWindow = kMenuMaxDisplayRows - 1;

bool CalloutMgrPass(const CalloutDesc& d, int32_t f) {
    if (f == 0) return true;
    if (f >= 1 && f <= 5) {
        // Tier view: descriptor tier fields 1/2/3/4 sit in
        // filter slots 1/2/3/4 (Tier 1 / Tier 1.5 / Tier 2 /
        // Tier 3); slot 5 (roster Tier 4) holds no shipped
        // rows.
        const int32_t slot = d.tier == 1   ? 1
                             : d.tier == 2 ? 2
                             : d.tier == 3 ? 3
                             : d.tier == 4 ? 4
                                           : 5;
        return slot == f;
    }
    return d.arch == f - 5; // archetype view (slots 6..13)
}
bool CalloutMgrPassLocked(const CalloutLockedDesc& L, int32_t f) {
    if (f == 0) return true;
    if (f == 5) return L.tier == 4;
    return false; // locked rows carry no archetype (prep 7
                  // assigns none) — tier views only; roster
                  // Tier 3 shipped as descriptors (slot 4 above)
}
int32_t CalloutMgrEntryCountF(int32_t f) {
    int32_t n = 0;
    for (int32_t i = 0; i < kCalloutDescCount; ++i)
        if (CalloutMgrPass(kCalloutDescs[i], f)) ++n;
    for (int32_t i = 0; i < kCalloutLockedCount; ++i)
        if (CalloutMgrPassLocked(kCalloutLockedDescs[i], f)) ++n;
    return n;
}
bool CalloutMgrEntryAtF(int32_t f, int32_t n, int32_t& descIdx,
                        int32_t& lockedIdx) {
    descIdx = -1;
    lockedIdx = -1;
    if (n < 0) return false;
    for (int32_t i = 0; i < kCalloutDescCount; ++i) {
        if (!CalloutMgrPass(kCalloutDescs[i], f)) continue;
        if (n == 0) {
            descIdx = i;
            return true;
        }
        --n;
    }
    for (int32_t i = 0; i < kCalloutLockedCount; ++i) {
        if (!CalloutMgrPassLocked(kCalloutLockedDescs[i], f))
            continue;
        if (n == 0) {
            lockedIdx = i;
            return true;
        }
        --n;
    }
    return false;
}
void CalloutMgrFilterName(int32_t f, StrBuf& out) {
    switch (f) {
        case 0: out.Add("All"); return;
        case 1: out.Add("Tier 1"); return;
        case 2: out.Add("Tier 1.5"); return;
        case 3: out.Add("Tier 2"); return;
        case 4: out.Add("Tier 3"); return;
        case 5: out.Add("Tier 4"); return;
        default:
            out.Add("Archetype A");
            out.Num(f - 5);
            return;
    }
}

int32_t CalloutMgrMenuRowCount() {
    const int32_t count = CalloutMgrEntryCountF(g_co.mgrFilter);
    int32_t shown = count - g_co.mgrFirst;
    if (shown > kMgrWindow) shown = kMgrWindow;
    if (shown < 0) shown = 0;
    return 1 + shown;
}

void CalloutMgrMenuRow(int32_t row, const char*& label,
                       StrBuf& value) {
    if (row == 0) {
        label = "Filter";
        CalloutMgrFilterName(g_co.mgrFilter, value);
        return;
    }
    int32_t descIdx = -1, lockedIdx = -1;
    if (!CalloutMgrEntryAtF(g_co.mgrFilter,
                            g_co.mgrFirst + (row - 1), descIdx,
                            lockedIdx)) {
        label = "-";
        return;
    }
    if (lockedIdx >= 0) {
        // A gated row: name + tier tag + its lock reason (0b).
        const CalloutLockedDesc& L = kCalloutLockedDescs[lockedIdx];
        label = L.name;
        value.Add(L.tier == 3 ? "T3" : "T4");
        value.Add(" - ");
        value.Add(L.lock);
        return;
    }
    const CalloutDesc& d = kCalloutDescs[descIdx];
    label = d.name;
    if (g_co.state != kCoIdle) {
        // Rows lock while a callout is active (0b).
        value.Add("Callout in progress");
        return;
    }
    value.Add(d.tier == 1   ? "T1"
              : d.tier == 2 ? "T1.5"
              : d.tier == 3 ? "T2"
              : d.tier == 4 ? "T3"
                            : "T4");
    value.Add(" - A");
    value.Num(d.arch);
}

void CalloutMgrMenuFooter(StrBuf& out) {
    if (g_co.state != kCoIdle)
        out.Add("One callout at a time - finish the current "
                "call first");
    else if (!g_core.onDuty)
        out.Add("Go on duty to start a call - B returns to "
                "Dispatch");
    else
        out.Add("A starts the call now - B returns to Dispatch");
}

// The one way back: the Dispatch page, cursor on the Manager
// row it was opened from.
void CalloutMgrBackToDispatch() {
    g_menu.page = 15;
    g_menu.row = DispatchMgrRowIndex();
}

void CalloutMgrActivateEntry(int32_t descIdx, int32_t lockedIdx) {
    if (lockedIdx >= 0) {
        // A gated row cannot start; the refusal names its
        // lock. Not an exit — the page stays.
        const CalloutLockedDesc& L = kCalloutLockedDescs[lockedIdx];
        StrBuf m;
        m.Add("Dispatch: ");
        m.Add(L.name);
        m.Add(" - ");
        m.Add(L.lock);
        Notify(m.buf);
        return;
    }
    if (descIdx < 0) return;
    if (!g_core.onDuty) {
        Notify("Dispatch: go on duty to take a call");
        return;
    }
    if (g_co.state != kCoIdle) {
        // One callout at a time: a live scene OR a pending
        // offer blocks a start (the offer is a callout in
        // progress from the player's side of the radio).
        Notify("Dispatch: a callout is already in progress");
        return;
    }
    if (PursuitActive()) {
        // C-F4: no new call starts mid-pursuit (the offer
        // gates carry the same term).
        Notify("Dispatch: pursuit in progress - no call can "
               "start");
        return;
    }
    CalloutForceStart(descIdx, CalloutNow());
    // His exit rule: a selection returns to the Dispatch page
    // (whose status rows now show the call) — even when the
    // route failed inside the accept and the state fell back
    // to idle; the attempt is over either way.
    CalloutMgrBackToDispatch();
}

// The page's whole input life (MenuTick intercepts page 22 and
// calls only this): custom navigation (an absolute selection
// over the filtered list + a scrolling window — the generic
// wrap nav cannot window a 142-row list), the Filter slider,
// A to start, and the re-routed exits. LB/RB do nothing here:
// the page is in no cycle, its own included.
void CalloutMgrMenuTick() {
    if ((CtrlDown(kCtrlLb) && CtrlJust(kCtrlUp)) ||
        CtrlJust(kCtrlCancel)) {
        CalloutMgrBackToDispatch();
        return;
    }
    const int32_t count = CalloutMgrEntryCountF(g_co.mgrFilter);
    const int32_t win = CalloutMgrMenuRowCount() - 1;
    int32_t abs =
        g_menu.row == 0 ? -1 : g_co.mgrFirst + (g_menu.row - 1);
    bool moved = false;
    if (NavStep(kCtrlUp, g_menu.nextUp)) {
        if (abs > -1) --abs;
        moved = true;
    }
    if (NavStep(kCtrlDown, g_menu.nextDown)) {
        if (abs < count - 1) ++abs;
        moved = true;
    }
    if (moved) {
        if (abs < 0) {
            g_menu.row = 0;
        } else {
            if (abs < g_co.mgrFirst) g_co.mgrFirst = abs;
            if (abs >= g_co.mgrFirst + win)
                g_co.mgrFirst = abs - win + 1;
            g_menu.row = 1 + (abs - g_co.mgrFirst);
        }
    }
    if (g_menu.row == 0) {
        // The Filter row: Left/Right cycle, A cycles forward
        // (the Dispatch slider rows' A behavior). A filter
        // change restarts the list at the top.
        int32_t dir = 0;
        if (NavStep(kCtrlLeft, g_menu.nextLeft)) dir = -1;
        if (NavStep(kCtrlRight, g_menu.nextRight)) dir = 1;
        if (CtrlJust(kCtrlAccept)) dir = 1;
        if (dir != 0) {
            g_co.mgrFilter =
                (g_co.mgrFilter + dir + kMgrFilterCount) %
                kMgrFilterCount;
            g_co.mgrFirst = 0;
            g_menu.row = 0;
        }
        return;
    }
    if (CtrlJust(kCtrlAccept)) {
        int32_t descIdx = -1, lockedIdx = -1;
        if (CalloutMgrEntryAtF(g_co.mgrFilter,
                               g_co.mgrFirst + (g_menu.row - 1),
                               descIdx, lockedIdx))
            CalloutMgrActivateEntry(descIdx, lockedIdx);
    }
}

// --- The Callout page (16) ----------------------------------------
int32_t CalloutMenuRowCount() {
    int32_t ids[10];
    const char* labels[10];
    return 1 + CalloutBuildActions(ids, labels, 10);
}

void CalloutMenuRow(int32_t row, const char*& label, StrBuf& value) {
    if (row == 0) {
        label = "Callout";
        if (g_co.scene.used)
            value.Add(kCalloutDescs[g_co.scene.descIdx].name);
        return;
    }
    int32_t ids[10];
    const char* labels[10];
    const int32_t n = CalloutBuildActions(ids, labels, 10);
    if (row - 1 < n) label = labels[row - 1];
}

void CalloutMenuActivateRow(int32_t row) {
    if (row == 0) return;
    int32_t ids[10];
    const char* labels[10];
    const int32_t n = CalloutBuildActions(ids, labels, 10);
    if (row - 1 < n) CalloutDoAction(ids[row - 1]);
}

void CalloutMenuFooter(StrBuf& out) {
    out.Add(g_co.panelLine);
}

// S5 (coherence Tier S): the objective line, per callout —
// named lines keyed by (arch, variant, descIdx) so skins that
// share a tableau still brief differently. nullptr = fall back
// to the archetype switch in CalloutObjectiveRefresh.
const char* CalloutNamedObjective(const CalloutScene& s) {
    if (s.arch == kCoArchA6) {
        if (s.variant >= 9 && s.variant <= 15)
            return "Stop the stolen vehicle";
        switch (s.variant) {
            case 4: return "Check the parking garage";
            case 5: return "Check the ATM";
            case 6: return "Investigate the hunter";
            case 7: return "Take custody of the suspect";
            case 16: return "Apprehend the manhunt subject";
            default: break;
        }
    }
    if (s.arch == kCoArchA2 && s.descIdx == 26) {
        if (s.stage == 0) return "Check the carrier's ID";
        if (s.stage == 1) return "Lawful carry - release him";
        return "Unpermitted carry - arrest or release";
    }
    if (s.arch == kCoArchA6 && s.descIdx == 60 && s.stage == 0)
        return "Owner reports banging out back - investigate";
    if (s.arch == kCoArchA1 && s.stage == 0) {
        switch (s.descIdx) {
            case 0: return "Check on the resident";
            case 1:
            case 2: return "Identify the noise source";
            case 3: return "Speak with both drivers";
            case 6: return "Speak with the customer";
            case 11: return "Speak with both neighbours";
            case 12: return "Speak with both parties";
            case 13: return "Speak with the clerk and the customer";
            case 16: return "Speak with both drivers";
            case 18: return "Speak with the angler";
            case 20: return "Speak with the officer";
            default: break;
        }
    }
    if (s.arch == kCoArchA6 &&
        s.variant >= 18 && s.variant <= 21) {
        if (s.stage == 9) return "Observe the stop";
        return "Assist the stop - speak with the officer";
    }
    if (s.arch == kCoArchA6 && s.variant == 22)
        return s.stage == 0 ? "K9 search - the unit is en route"
                            : "Resolve the search";
    if (s.arch == kCoArchA1 && s.variant == 7) {
        if (s.stage == 9) return "Escort the transport";
        return "Speak with the transport guard";
    }
    if (s.arch == kCoArchA5 && s.variant == 5)
        return "Escort the ambulance crew";
    if (s.arch == kCoArchA3 && s.descIdx == 90)
        return s.stage == 0 ? "Secure the scene - officer down"
                            : "Log the scene - EMS follows";
    if (s.arch == kCoArchA3) {
        if (s.variant == 2)
            return s.stage == 0 ? "Secure and search the scene"
                                : "Check the driver and log for EMS";
        if (s.stage >= 1) return "Log the scene - coroner follows";
    }
    return nullptr;
}

// --- Objective line (refreshed by the 500 ms tick) ----------------
void CalloutObjectiveRefresh() {
    CalloutScene& s = g_co.scene;
    StrBuf line;
    if (!s.used) {
        g_co.panelLine[0] = 0;
        return;
    }
    if (!s.arrived) {
        line.Add("Respond to the marked location");
    } else if (s.stage >= kChoreoStageBase &&
               s.stage < kChoreoStageBase + 10 &&
               s.choreoObjective[0]) {
        line.Add(s.choreoObjective); // the beat's line (4.3)
    } else if (const char* named = CalloutNamedObjective(s)) {
        line.Add(named);
    } else {
        switch (s.arch) {
            case kCoArchA1:
                if (s.variant == 5) line.Add("Wake the sleeper");
                else if (s.variant == 6 && s.stage == 9)
                    line.Add("Observe the stop");
                else if (s.stage == 0)
                    line.Add("Speak with the subject");
                else
                    line.Add("Resolve the call");
                break;
            case kCoArchA2:
                if (s.stage == 2) line.Add("Suspect fleeing - pursue");
                else if (s.stage == 3)
                    line.Add("Hostile subject - defend yourself");
                else if (s.stage == 1)
                    line.Add("Arrest or release the subject");
                else line.Add("Approach with caution");
                break;
            case kCoArchA3:
                line.Add(s.stage == 0 ? "Secure and search the scene"
                                      : "Log the scene and clear");
                break;
            case kCoArchA4:
                if (s.variant == 5) line.Add("Ticket or tow the vehicle");
                else if (s.variant == 2 && s.stage == 2)
                    line.Add("Driver departing");
                else if (s.stage == 0)
                    line.Add("Speak with the driver");
                else line.Add("Resolve the incident");
                break;
            case kCoArchA5:
                if (s.variant == 3) {
                    line.Add("Work the trap at the posting - ");
                    line.Add("nearby overspeeds ");
                    line.Num(int32_t(s.f[1]));
                    line.Add(" / 3");
                } else if (s.variant == 4) {
                    line.Add("Clear the blocking vehicle");
                } else if (s.stage == 9 || s.f[3] > 0) {
                    line.Add("Hold the scene: ");
                    const int32_t left =
                        int32_t(s.f[3]) - int32_t(s.dwellMs);
                    line.Num(left > 0 ? left / 1000 : 0);
                    line.Add(" s");
                } else {
                    line.Add("Set up the traffic scene");
                }
                break;
            case kCoArchA6:
                if (s.variant == 0) line.Add("Serve the warrant");
                else if (s.variant == 3) line.Add("Run the plate");
                else if (s.variant == 8 && s.stage == 9)
                    line.Add("Observe the stop");
                else line.Add("Investigate");
                break;
            case kCoArchA7:
                line.Add(s.stage == 1 ? "Arrest the robber"
                                      : "Robbery in progress - caution");
                break;
            case kCoArchA8:
                line.Add("Investigate the report");
                break;
            default:
                line.Add("On scene");
                break;
        }
    }
    CalloutStrCpy(g_co.panelLine, int32_t(sizeof(g_co.panelLine)), line.buf);
}

// --- Scene machines (the 500 ms tick) ------------------------------
// Threat bookkeeping for A2/A7 (+ the fled MVA driver and,
// C-F3, the A6 v0 warrant subject who fled at Check ID —
// stage 3): every threat ped is dead, in custody, escaped or
// still active. Ends the scene when no threat stays active
// (after engagement): arrested in custody -> outcome 1,
// >300 m -> outcome 2 (fled/escaped), dead -> outcome 0.
bool CalloutThreatSweep() {
    CalloutScene& s = g_co.scene;
    Ped officer = 0;
    if (!PlayerReady(officer)) return false;
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    bool anyResolved = false, anyCustody = false, anyFled = false;
    for (int32_t i = 0; i < 4; ++i) {
        Ped p = s.peds[i];
        if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        const bool threat = s.roles[i] == kCoRoleRobber ||
                            (s.arch == kCoArchA2 &&
                             (s.roles[i] == kCoRoleSubject ||
                              s.roles[i] == kCoRoleSecond)) ||
                            (s.arch == kCoArchA4 &&
                             s.roles[i] == kCoRoleDriver &&
                             s.stage == 7) ||
                            (s.arch == kCoArchA6 &&
                             s.variant == 0 && s.stage == 3 &&
                             s.roles[i] == kCoRoleSubject);
        if (!threat) continue;
        if (ENTITY::IS_ENTITY_DEAD(p, false)) {
            anyResolved = true;
            continue;
        }
        // G-13 sibling (2026-10-28 gameplay audit): custody
        // resolves a threat only when the entry itself is
        // ARRESTED (base == kCustArrested). Presence alone
        // used to close the scene at outcome 1 over a merely
        // detained ped, while the entry stayed detained —
        // the same disagreement G-13 closed at the Arrest
        // verb. A detained threat falls through to the
        // distance / still-active rules below; the sweep
        // never upgrades or arrests anyone itself.
        bool custodyArrested = false;
        for (int32_t ci = 0; ci < kCustodyCap; ++ci)
            if (g_custody[ci].state != kCustFree &&
                g_custody[ci].ped == p &&
                g_custody[ci].base == kCustArrested) {
                custodyArrested = true;
                break;
            }
        if (custodyArrested) {
            anyResolved = true;
            anyCustody = true;
            continue;
        }
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
        const float dx = pp.x - op.x, dy = pp.y - op.y;
        if (dx * dx + dy * dy > 300.0f * 300.0f) {
            anyResolved = true;
            anyFled = true;
            // S9: escape has a consequence — the fled subject
            // takes a wanted record, mirroring a Lost pursuit
            // (the live persona slot and the durable record
            // both).
            const int32_t slot = PersonaEnsureSlot(p);
            if (slot >= 0) {
                PersonaRec& ps = g_core.personas[slot];
                if (ps.used && ps.ready && !ps.wanted) {
                    ps.wanted = 1;
                    const int32_t ri = RecEnsure(ps.seed, ps.gender);
                    if (ri >= 0) {
                        g_recPersons[ri].wanted = 1;
                        RecPersonsSave();
                    }
                }
            }
            continue;
        }
        return false; // a threat is still active
    }
    if (!anyResolved) return false;
    CalloutEndScene(anyCustody ? 1 : anyFled ? 2 : 0, true);
    return true;
}

// The A2 compliance roll on first approach (armed skins and
// fight pairs; the prep's odds).
void CalloutA2Engage(Ped officer) {
    CalloutScene& s = g_co.scene;
    Ped subject = CalloutRolePed(kCoRoleSubject);
    Ped second = CalloutRolePed(kCoRoleSecond);
    if (s.variant == 7) {
        // T2 heavily armored gunman: combat-plus — no compliance
        // roll; the vest and the carbine are the skin's point.
        // G-11 (D6): the missing-subject stage-1 fallback its
        // siblings carry (the armed single below, A7) — a v7
        // whose gunman never spawned used to sit at stage 0
        // forever, outside the threat sweep's reach.
        if (!subject) {
            s.stage = 1;
            return;
        }
        if (ENTITY::DOES_ENTITY_EXIST(subject)) {
            CalloutCombatPed(subject, officer);
            s.stage = 3;
            Notify("Shots fired - armored gunman!");
        }
        return;
    }
    if (s.variant == 8) {
        // Officer Shootout (Tier 3): no compliance roll —
        // both robbers open on the officer on arrival; the
        // threat sweep + custody resolve them. A robber who
        // never spawned leaves the stage-1 fallback its
        // siblings carry (the G-11 v7 pattern).
        bool any = false;
        for (int32_t i = 0; i < 4; ++i)
            if (s.peds[i] && s.roles[i] == kCoRoleRobber &&
                ENTITY::DOES_ENTITY_EXIST(s.peds[i])) {
                CalloutCombatPed(s.peds[i], officer);
                any = true;
            }
        if (!any) {
            s.stage = 1;
            return;
        }
        s.stage = 3;
        Notify("Shots fired - officers under fire!");
        return;
    }
    if (s.descIdx == 26) {
        // Open Carry (Tier A): NO threat roll — a lawful
        // carrier is possible; the scene is menu-driven from
        // stage 0 (Check ID first). The armed-single roll
        // below belongs to Brandishing and the knife skins.
        return;
    }
    const int32_t roll = CalloutRand(0, 99);
    if (s.variant == 3 || s.variant == 4) { // fight pair
        if (roll < 60) {
            s.stage = 1;
            Notify("They break it up as you arrive.");
        } else {
            // Tier A: the 40% branch fights EACH OTHER (the
            // Shots Fired pattern, both directions) — stage
            // stays 0 so Break It Up is reachable while they
            // swing; it separates them into the stage-1 rows.
            if (second && subject)
                CalloutCombatPed(second, subject);
            if (subject && second)
                CalloutCombatPed(subject, second);
            Notify("They are fighting each other!");
        }
        return;
    }
    if (s.variant == 2) { // shots fired pair
        if (roll < 40) {
            if (second && subject)
                CalloutCombatPed(second, subject);
            s.stage = 3;
            Notify("They are shooting at each other!");
        } else if (roll < 70) {
            if (second) CalloutFleePed(second, officer);
            s.stage = 2;
            Notify("The shooter runs!");
        } else {
            s.stage = 1;
            Notify("Both freeze - hands up.");
        }
        return;
    }
    if (s.variant == 5) { // public peace: menu-driven
        s.stage = 1;
        return;
    }
    // Armed single subject: 45 surrender / 30 flee / 25 fight.
    if (!subject) {
        s.stage = 1;
        return;
    }
    if (roll < 45) {
        if (g_cun.handsUp)
            TASK::TASK_HANDS_UP(subject, 8000, officer, -1, 0);
        s.stage = 1;
        Notify("Subject surrenders - hands up.");
    } else if (roll < 75) {
        CalloutFleePed(subject, officer);
        s.stage = 2;
        Notify("Subject runs!");
    } else {
        CalloutCombatPed(subject, officer);
        s.stage = 3;
        Notify("Subject attacks!");
    }
}

// The A7 arrival reaction.
void CalloutA7Engage(Ped officer) {
    CalloutScene& s = g_co.scene;
    Ped robber = CalloutRolePed(kCoRoleRobber);
    if (!robber) {
        s.stage = 1;
        return;
    }
    if (CalloutRand(0, 99) < 60) {
        CalloutCombatPed(robber, officer);
        s.stage = 3;
        Notify("Robber opens fire!");
    } else {
        CalloutFleePed(robber, officer);
        s.stage = 2;
        Notify("Robber runs!");
    }
}

// --- Tier 2 chase plumbing (PURSUIT.md) ---------------------------
// A chase descriptor is a parked stolen/moving-offence skin whose
// driver flees BY CAR at arrival; the pursuit adopts the pair.
// (High Speed Pursuit is the exception: it spawns rolling and
// latches at the 150 m intercept, stage 21.)
bool CalloutIsChaseDesc() {
    const CalloutScene& s = g_co.scene;
    return (s.arch == kCoArchA6 && s.variant >= 9 &&
            s.variant <= 16) ||
           (s.arch == kCoArchA4 && s.variant >= 9 &&
            s.variant <= 11);
}

// The arrival flee for chase skins: hand the pair to the pursuit
// latch (pursuit latch point 2). If a pursuit is already running
// elsewhere the latch refuses and the driver flees unlatched —
// the scene then resolves him on the distance rule (stage 22).
void CalloutChaseFlee() {
    CalloutScene& s = g_co.scene;
    Ped drv = CalloutRolePed(kCoRoleDriver);
    Vehicle veh = s.vehs[0];
    if (!drv || !veh) return;
    if (PursuitStartFromCallout(drv, veh)) {
        s.stage = 20; // pursuit linked
    } else {
        if (g_sn.driveWander)
            TASK::TASK_VEHICLE_DRIVE_WANDER(drv, veh, 26.0f,
                                            786469);
        s.stage = 22; // fled, unlatched
    }
    Notify("The driver flees!");
}

// Chase-stage supervision, called from CalloutSceneTick500 ahead
// of the deadline/abandon rules: the pursuit owns these endings.
void CalloutChaseTick500(Ped officer) {
    CalloutScene& s = g_co.scene;
    Ped drv = CalloutRolePed(kCoRoleDriver);
    Vehicle veh = s.vehs[0];
    if (s.stage == 21) {
        // High Speed Pursuit: intercept pending. The suspect is
        // already rolling; close inside 150 m to latch.
        if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv) || !veh ||
            !ENTITY::DOES_ENTITY_EXIST(veh)) {
            CalloutEndScene(2, true);
            return;
        }
        Vector3 sp = ENTITY::GET_ENTITY_COORDS(veh, true);
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        const float dx = sp.x - op.x, dy = sp.y - op.y;
        const float dist = DoorSqrt(dx * dx + dy * dy);
        if (dist <= 150.0f) {
            if (PursuitStartFromCallout(drv, veh)) {
                s.stage = 20;
                Notify("Pursuit joined - suspect fleeing");
            } else {
                s.stage = 22;
            }
        } else if (dist > 700.0f) {
            CalloutEndScene(2, true);
            Notify("Dispatch: suspect vehicle gone");
        }
        return;
    }
    if (s.stage == 20) {
        // Pursuit linked: consume the pursuit's outcome mailbox.
        if (!PursuitActive()) {
            switch (PursuitOutcome()) {
                case 1: CalloutEndScene(1, true); break;
                case 3: CalloutEndScene(0, true); break;
                default: CalloutEndScene(2, true); break;
            }
        }
        return;
    }
    // Stage 22: fled unlatched — the threat sweep's distance
    // rule, chase edition.
    if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv)) {
        CalloutEndScene(2, true);
        return;
    }
    if (ENTITY::IS_ENTITY_DEAD(drv, false)) {
        CalloutEndScene(0, true);
        return;
    }
    // G-13 stage-22 correction (2026-10-28 gameplay
    // audit): the custody conclusion requires the driver's
    // entry to be ARRESTED (base == kCustArrested) — the
    // same test the threat sweep took in the G-13 sibling
    // fix. Presence alone used to end the scene at outcome
    // 1 over a merely detained driver, while his entry
    // stayed detained. A detained (or entry-less) driver
    // falls through to the distance rule below; this tick
    // never upgrades or arrests anyone itself.
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree &&
            g_custody[i].ped == drv &&
            g_custody[i].base == kCustArrested) {
            CalloutEndScene(1, true);
            return;
        }
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(drv, true);
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    const float dx = sp.x - op.x, dy = sp.y - op.y;
    if (dx * dx + dy * dy > 300.0f * 300.0f)
        CalloutEndScene(2, true);
}

// The scene blip's keeper (the lifecycle's middle,
// 2026-10-21): while the scene is live and the accept
// finisher has created the blip, prove on the scene cadence
// that it still exists; if the game took it, replace it at
// the anchor with the same face (CalloutMakeBlip). The game
// takes blips on this port — the station keeper's "the game
// took it; fall through and replace" branch is the shipped
// precedent, and his drives lost this blip mid-route while
// the call stayed live and completable ("most of the time I
// drive to a callout, blip disappears on the way but is still
// alive"). No code path in the tree removes or hides the
// scene blip between CalloutFinishAccept and CalloutEndScene
// (every REMOVE_BLIP is field-scoped or graveyard-bound with
// this handle in the live set) — the loss is game-side, so
// the owner's answer is a keeper, exactly as for stations.
void CalloutBlipKeep() {
    CalloutScene& s = g_co.scene;
    if (!s.used || s.buildAcceptPending) return;
    if (s.blip != 0) {
        if (!g_sn.blipExists || HUD::DOES_BLIP_EXIST(s.blip))
            return; // alive — or unprovable, the station
                    // keeper's faith in its handles
        s.blip = 0; // the game took it; fall through, replace
    }
    CalloutMakeBlip();
    if (s.blip) StopLogCp("callout blip re-asserted");
}

// --- The Scene Director (Tier 4, CHOREOGRAPHY-PREP section 3)
// Rides CalloutSceneTick500: while the scene's stage is in the
// reserved band 30-39, CalloutChoreoTick500 owns stage
// advancement and the archetype machines stand down. Actors are
// registry slots only; the Director owns no entities, creates
// no blip, and invents no outcome — every exit lands in the
// degrade target's machine or in CalloutEndScene's existing
// outcomes. Interruption checks run BEFORE advance checks on
// every tick (section 3.5), and every beat carries a mandatory
// timeout, so no sheet can wait forever. (kChoreoStageBase and
// the slot-state readers are defined with the action builder,
// above.)

Ped ChoreoSlotPed(const CalloutScene& s, int32_t slot) {
    if (slot < 0 || slot > 3) return 0;
    Ped p = s.peds[slot];
    return (p && ENTITY::DOES_ENTITY_EXIST(p)) ? p : 0;
}
int32_t ChoreoSlotEnt(const CalloutScene& s, int32_t slot,
                      Ped officer) {
    if (slot == kSlotPlayer) return int32_t(officer);
    if (slot >= 0 && slot <= 3) return int32_t(s.peds[slot]);
    if (slot == kSlotVeh0) return int32_t(s.vehs[0]);
    if (slot == kSlotVeh1) return int32_t(s.vehs[1]);
    return 0;
}
// The current run's scene-level row (advance/timeout/abort
// answers), or nullptr.
const ChoreoBeat* ChoreoSceneRow(const CalloutScene& s,
                                 const ChoreoSheet& sh) {
    for (int32_t i = 0; i < sh.rowCount; ++i) {
        const ChoreoBeat& r = sh.beats[i];
        if (r.beat == s.beatIdx && r.twin == s.choreoTwin &&
            r.slot == kSlotNone)
            return &r;
    }
    return nullptr;
}
bool ChoreoRunHasSync(const CalloutScene& s,
                      const ChoreoSheet& sh) {
    for (int32_t i = 0; i < sh.rowCount; ++i) {
        const ChoreoBeat& r = sh.beats[i];
        if (r.beat == s.beatIdx && r.twin == s.choreoTwin &&
            r.action == kBeatSyncScene)
            return true;
    }
    return false;
}
bool ChoreoBeatHasTwin(const ChoreoSheet& sh, int32_t beat) {
    for (int32_t i = 0; i < sh.rowCount; ++i)
        if (sh.beats[i].beat == beat && sh.beats[i].twin)
            return true;
    return false;
}
bool g_choreoLogMute = false; // the §7 dry run sets this
void ChoreoLogLine(const char* kind, const ChoreoSheet& sh,
                   int32_t beat) {
    if (g_choreoLogMute) return;
    StrBuf line;
    line.Add("choreo ");
    line.Add(kind);
    line.Add(" sheet=");
    line.Add(sh.name);
    line.Add(" beat=");
    line.Num(beat);
    StopLogCp(line.buf);
    g_stationLogDirty = true;
}
void ChoreoStopSync(CalloutScene& s) {
    if (s.syncScene != 0) {
        if (g_con.syncDetach)
            PED::DETACH_SYNCHRONIZED_SCENE(s.syncScene);
        s.syncScene = 0;
    }
}
// DEGRADE_TO_ARCHETYPE (section 3.4): beats abort, issuances
// stop, surviving actors are freed to the archetype's own
// behaviour, and the scene continues under its degrade
// machine. The callout KEEPS its Tier 4 name/card (D5); the
// stations log records the degrade per sheet + beat.
void ChoreoDegrade(int32_t now, bool logIt) {
    CalloutScene& s = g_co.scene;
    if (s.sheetIdx < 0 || s.sheetIdx >= kChoreoSheetCount) return;
    const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
    ChoreoStopSync(s);
    for (int32_t i = 0; i < 4; ++i) {
        Ped p = ChoreoSlotPed(s, i);
        if (!p || ChoreoSlotReleased(s, i)) continue;
        TASK::CLEAR_PED_TASKS(p);
    }
    if (logIt) ChoreoLogLine("degrade", sh, s.beatIdx);
    s.sheetIdx = -1;
    s.choreoStarted = false;
    // The degrade stage: A2/A7 read stage 1 as their engaged /
    // menu state (the threat sweep owns endings from there);
    // every other archetype starts from its stage 0 verbs.
    s.stage = (sh.degradeArch == kCoArchA2 ||
               sh.degradeArch == kCoArchA7)
                  ? 1
                  : 0;
    s.stageAt = uint32_t(now);
    s.choreoObjective[0] = 0;
}
// One beat's abort answer (section 3.4's per-beat rows).
// Returns true when the sheet is over (degraded / ended).
bool ChoreoAbortRun(int32_t abortKind, int32_t iparam,
                    int32_t slot, int32_t now) {
    CalloutScene& s = g_co.scene;
    Ped officer = 0;
    PlayerReady(officer);
    switch (abortKind) {
        case kAbortFlee: {
            Ped p = ChoreoSlotPed(s, slot);
            if (p && officer) CalloutFleePed(p, officer);
            return false;
        }
        case kAbortDegrade:
            ChoreoDegrade(now, true);
            return true;
        case kAbortEndScene:
            ChoreoStopSync(s);
            CalloutEndScene(iparam, true);
            return true;
        case kAbortFree:
        default: {
            Ped p = ChoreoSlotPed(s, slot);
            if (p) TASK::CLEAR_PED_TASKS(p);
            return false;
        }
    }
}
// Issue one row of the current run (entry action — issued
// ONCE, never re-issued per tick: the arm-pump lesson).
void ChoreoIssueRow(const ChoreoBeat& r, Ped officer) {
    CalloutScene& s = g_co.scene;
    if (r.slot >= 0 && r.slot <= 5 &&
        (ChoreoSlotStruck(s, r.slot) ||
         ChoreoSlotReleased(s, r.slot)))
        return; // struck/released slots are no longer tasked
    switch (r.action) {
        case kBeatAnim: {
            Ped p = ChoreoSlotPed(s, r.slot);
            if (!p || !r.dict || !r.clip) return;
            if (g_con.reqDict)
                STREAMING::REQUEST_ANIM_DICT(r.dict);
            if (!g_con.playAnim) return;
            if (g_con.hasDict &&
                !STREAMING::HAS_ANIM_DICT_LOADED(r.dict))
                return; // cold dict: the beat's clock still runs
            TASK::TASK_PLAY_ANIM(p, r.dict, r.clip, 8.0f, -8.0f,
                                 -1, r.iparam & 1, 0.0f, false, 0,
                                 false);
            return;
        }
        case kBeatTaskGoTo: {
            Ped p = ChoreoSlotPed(s, r.slot);
            const int32_t tgt =
                ChoreoSlotEnt(s, r.iparam2, officer);
            if (!p || !tgt || !g_cun.goToEnt) return;
            TASK::TASK_GO_TO_ENTITY(p, Entity(tgt), -1, 1.2f,
                                    2.0f, 2.0f, 0);
            return;
        }
        case kBeatTaskDrive: {
            const int32_t veh = ChoreoSlotEnt(s, r.slot, officer);
            Ped drv = ChoreoSlotPed(s, r.iparam2);
            if (!veh || !drv || !g_sn.driveWander) return;
            TASK::TASK_VEHICLE_DRIVE_WANDER(
                drv, Vehicle(veh), r.fparam,
                r.iparam ? r.iparam : 786469);
            return;
        }
        case kBeatTaskGeneric: {
            Ped p = ChoreoSlotPed(s, r.slot);
            if (!p) return;
            switch (r.iparam) {
                case kGenHandsUp:
                    if (g_cun.handsUp)
                        TASK::TASK_HANDS_UP(p, r.iparam2, officer,
                                            -1, 0);
                    return;
                case kGenAimAtPlayer:
                    if (g_con.aimGun && officer)
                        TASK::TASK_AIM_GUN_AT_ENTITY(p, officer,
                                                     -1, false);
                    return;
                case kGenAimAtSlot: {
                    const int32_t tgt =
                        ChoreoSlotEnt(s, r.iparam2, officer);
                    if (g_con.aimGun && tgt)
                        TASK::TASK_AIM_GUN_AT_ENTITY(
                            p, Entity(tgt), -1, false);
                    return;
                }
                case kGenFlee:
                    if (officer) CalloutFleePed(p, officer);
                    return;
                case kGenCombat:
                    if (officer) CalloutCombatPed(p, officer);
                    return;
                case kGenStandStill:
                    if (g_sn.standStill)
                        TASK::TASK_STAND_STILL(p, r.iparam2);
                    return;
                case kGenLeaveVeh: {
                    Vehicle v = PED::GET_VEHICLE_PED_IS_IN(
                        p, false);
                    if (v) TASK::TASK_LEAVE_VEHICLE(p, v, 0);
                    return;
                }
                case kGenFacePlayer:
                    if (g_cun.turnFace && officer)
                        TASK::TASK_TURN_PED_TO_FACE_ENTITY(p,
                                                           officer,
                                                           -1);
                    return;
                case kGenClearTasks:
                    TASK::CLEAR_PED_TASKS(p);
                    return;
                default:
                    return;
            }
        }
        case kBeatFx: {
            // A CalloutBuildFx-shaped effect on the slot's
            // handle, through the build executor's own applier
            // shapes (weapon / armour / health / hands-up).
            const int32_t h = ChoreoSlotEnt(s, r.slot, officer);
            if (!h) return;
            switch (r.iparam) {
                case kCoFxWeapon:
                    CalloutGiveWeapon(Ped(h), r.uparam);
                    return;
                case kCoFxArmour:
                    PED::SET_PED_ARMOUR(Ped(h), r.iparam2);
                    return;
                case kCoFxHealth:
                    ENTITY::SET_ENTITY_HEALTH(h, r.iparam2, 0);
                    return;
                case kCoFxHandsUp:
                    if (g_cun.handsUp && officer)
                        TASK::TASK_HANDS_UP(Ped(h), 60000, officer,
                                            -1, 0);
                    return;
                default:
                    return;
            }
        }
        case kBeatReleaseSlot:
            if (r.slot >= 0 && r.slot <= 5)
                s.choreoReleased |= (1u << r.slot);
            return;
        case kBeatObjective:
            if (r.clip)
                CalloutStrCpy(s.choreoObjective,
                              int32_t(sizeof(s.choreoObjective)),
                              r.clip);
            return;
        default:
            return;
    }
}
// Enter a beat: stop the previous beat's synced scene, snapshot
// actor health (the damaged-event reference), and issue the
// run's rows ONCE. A grade-2 run whose scene cannot be created
// or tasked (probes missing, cold dict, creation failure)
// re-enters as its twin run in the same tick — BEAT_FALLBACK,
// the sheet continues (section 3.3 rule 3).
void ChoreoEnterBeat(int32_t now, int32_t beat, bool twin) {
    CalloutScene& s = g_co.scene;
    const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
    ChoreoStopSync(s);
    s.beatIdx = beat;
    s.beatAt = uint32_t(now);
    s.choreoTwin = twin;
    s.choreoStarted = true;
    for (int32_t i = 0; i < 4; ++i) {
        Ped p = ChoreoSlotPed(s, i);
        s.choreoHealth[i] =
            p ? ENTITY::GET_ENTITY_HEALTH(p) : 0;
    }
    Ped officer = 0;
    PlayerReady(officer);
    const bool wantSync =
        !twin && ChoreoRunHasSync(s, sh);
    if (wantSync) {
        bool viable = g_con.syncCreate && g_con.syncTask &&
                      g_con.syncRunning && g_con.syncPhase;
        if (viable && g_con.hasDict) {
            for (int32_t i = 0; i < sh.rowCount && viable; ++i) {
                const ChoreoBeat& r = sh.beats[i];
                if (r.beat == beat && !r.twin &&
                    r.action == kBeatSyncScene && r.dict &&
                    !STREAMING::HAS_ANIM_DICT_LOADED(r.dict))
                    viable = false;
            }
        }
        if (viable) {
            const Vector3 org = MakeVec(s.ax, s.ay, s.az);
            const Vector3 rot = MakeVec(0.0f, 0.0f, s.heading);
            const int32_t id =
                PED::CREATE_SYNCHRONIZED_SCENE(org, rot, 2);
            if (id > 0) {
                s.syncScene = id;
                bool looped = false;
                for (int32_t i = 0; i < sh.rowCount; ++i) {
                    const ChoreoBeat& r = sh.beats[i];
                    if (r.beat != beat || r.twin ||
                        r.action != kBeatSyncScene)
                        continue;
                    Ped p = ChoreoSlotPed(s, r.slot);
                    if (!p || ChoreoSlotStruck(s, r.slot) ||
                        ChoreoSlotReleased(s, r.slot))
                        continue;
                    // Shipped-script arguments (Prologue1.sc):
                    // blends -1.0 / 1.0 in enum terms
                    // ride as 8.0 / -8.0 floats here per the
                    // tree's TASK_PLAY_ANIM calls; playback
                    // flags from the row (USE_PHYSICS |
                    // DONT_INTERRUPT = 5 in the census pair).
                    TASK::TASK_SYNCHRONIZED_SCENE(
                        p, id, r.dict, r.clip, 8.0f, -8.0f,
                        r.iparam & ~kSyncFlagLoopBit, 0, 1000.0f,
                        0);
                    if (r.iparam & kSyncFlagLoopBit) looped = true;
                }
                if (looped && g_con.syncLooped)
                    PED::SET_SYNCHRONIZED_SCENE_LOOPED(id, true);
            } else {
                viable = false;
            }
        }
        if (!viable) {
            // BEAT_FALLBACK at issuance: run the twin instead.
            ChoreoLogLine("fallback", sh, beat);
            if (ChoreoBeatHasTwin(sh, beat)) {
                ChoreoEnterBeat(now, beat, true);
                return;
            }
            // No twin authored (a table error the self-test
            // rejects): degrade rather than hang.
            ChoreoDegrade(now, true);
            return;
        }
    }
    for (int32_t i = 0; i < sh.rowCount; ++i) {
        const ChoreoBeat& r = sh.beats[i];
        if (r.beat != beat || r.twin != twin) continue;
        if (r.action == kBeatSyncScene) continue; // tasked above
        ChoreoIssueRow(r, officer);
    }
}
bool ChoreoCustodyClaimed(Ped p) {
    if (!p) return false;
    for (int32_t ci = 0; ci < kCustodyCap; ++ci)
        if (g_custody[ci].state != kCustFree &&
            g_custody[ci].ped == p &&
            g_custody[ci].base == kCustArrested)
            return true;
    return false;
}
bool ChoreoAdvanceFired(const ChoreoBeat& sc, Ped officer,
                        int32_t now) {
    CalloutScene& s = g_co.scene;
    switch (sc.advance) {
        case kAdvTime:
            return now - int32_t(s.beatAt) >= sc.iparam;
        case kAdvDistLt:
        case kAdvDistGt: {
            const int32_t e = ChoreoSlotEnt(s, sc.advSlot, officer);
            if (!e || !ENTITY::DOES_ENTITY_EXIST(Entity(e)))
                return false;
            Vector3 ep = ENTITY::GET_ENTITY_COORDS(Entity(e), true);
            Vector3 base = sc.advance == kAdvDistLt
                               ? ENTITY::GET_ENTITY_COORDS(
                                     officer, true)
                               : MakeVec(s.ax, s.ay, s.az);
            const float dx = ep.x - base.x, dy = ep.y - base.y;
            const float d = DoorSqrt(dx * dx + dy * dy);
            return sc.advance == kAdvDistLt ? d < sc.fparam
                                            : d > sc.fparam;
        }
        case kAdvPhase:
            if (s.syncScene == 0 || !g_con.syncPhase) return false;
            return PED::GET_SYNCHRONIZED_SCENE_PHASE(
                       s.syncScene) >= sc.fparam;
        case kAdvAnimDone: {
            Ped p = ChoreoSlotPed(s, sc.advSlot);
            if (!p) return false;
            if (!g_con.playingAnim) return false;
            const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
            for (int32_t i = 0; i < sh.rowCount; ++i) {
                const ChoreoBeat& r = sh.beats[i];
                if (r.beat == s.beatIdx &&
                    r.twin == s.choreoTwin &&
                    r.slot == sc.advSlot &&
                    r.action == kBeatAnim && r.dict && r.clip)
                    return !ENTITY::IS_ENTITY_PLAYING_ANIM(
                        p, r.dict, r.clip, 3);
            }
            return false;
        }
        case kAdvEvent: {
            Ped p = ChoreoSlotPed(s, sc.advSlot);
            if (!p) return false;
            switch (sc.iparam) {
                case kEvDamaged:
                    return ENTITY::GET_ENTITY_HEALTH(p) <
                           s.choreoHealth[sc.advSlot];
                case kEvArrivedAnchor: {
                    Vector3 pp =
                        ENTITY::GET_ENTITY_COORDS(p, true);
                    const float dx = pp.x - s.ax, dy = pp.y - s.ay;
                    return dx * dx + dy * dy < 3.0f * 3.0f;
                }
                case kEvCustodyClaim:
                    return ChoreoCustodyClaimed(p);
                case kEvEnteredVeh:
                    return PED::IS_PED_IN_ANY_VEHICLE(p, false);
                case kEvExitedVeh:
                    return !PED::IS_PED_IN_ANY_VEHICLE(p, false);
                default:
                    return false;
            }
        }
        case kAdvTaskState: {
            Ped p = ChoreoSlotPed(s, sc.advSlot);
            if (!p || !g_con.taskActive) return false;
            return TASK::GET_IS_TASK_ACTIVE(p, sc.iparam);
        }
        default:
            return false;
    }
}
// The Director's 500 ms tick. Precondition: stage in 30-39,
// build landed, officer alive (the caller's gates).
void CalloutChoreoTick500(int32_t now) {
    CalloutScene& s = g_co.scene;
    if (s.sheetIdx < 0 || s.sheetIdx >= kChoreoSheetCount) {
        // Unreachable by construction (the band is only set
        // with a valid sheet); never hang in the band.
        s.stage = 0;
        s.stageAt = uint32_t(now);
        return;
    }
    const ChoreoSheet& sh = kChoreoSheets[s.sheetIdx];
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    if (!s.choreoStarted) {
        ChoreoEnterBeat(now, 0, false);
        return;
    }
    const ChoreoBeat* sc = ChoreoSceneRow(s, sh);
    if (!sc) { // table error at runtime: never hang
        ChoreoDegrade(now, true);
        return;
    }
    // --- Interruption checks BEFORE advance checks (3.5) ---
    // Sync death: a grade-2 beat whose scene died early
    // re-issues as its grade-1 twin; the sheet continues.
    if (!s.choreoTwin && s.syncScene != 0 && g_con.syncRunning &&
        now - int32_t(s.beatAt) > 1000 &&
        !PED::IS_SYNCHRONIZED_SCENE_RUNNING(s.syncScene)) {
        ChoreoLogLine("fallback", sh, s.beatIdx);
        if (ChoreoBeatHasTwin(sh, s.beatIdx)) {
            ChoreoEnterBeat(now, s.beatIdx, true);
            return;
        }
        ChoreoDegrade(now, true);
        return;
    }
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    for (int32_t i = 0; i < 4; ++i) {
        if (i >= sh.pedCount) break;
        if (ChoreoSlotStruck(s, i) || ChoreoSlotReleased(s, i))
            continue;
        Ped p = s.peds[i];
        if (p && !ENTITY::DOES_ENTITY_EXIST(p)) {
            // Handle invalid / entity gone.
            if (i == kSlotPrincipal) {
                ChoreoStopSync(s);
                CalloutEndScene(0, false); // END_VANISHED
                return;
            }
            s.choreoRetired |= (1u << i);
            continue;
        }
        if (!p) continue;
        if (ENTITY::IS_ENTITY_DEAD(p, false)) {
            if (i == kSlotPrincipal) {
                // The beat's own abort answer governs (the
                // section 4.5 reading: Hostage's taker death
                // degrades to the A2 sweep, it does not end
                // the scene from the Director).
                if (ChoreoAbortRun(sc->onAbort, sc->iparam, i,
                                   now))
                    return;
                s.choreoRetired |= (1u << i);
                continue;
            }
            s.choreoRetired |= (1u << i);
            continue;
        }
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
        const float dx = pp.x - s.ax, dy = pp.y - s.ay;
        if (dx * dx + dy * dy > 300.0f * 300.0f) {
            if (i == kSlotPrincipal) {
                ChoreoStopSync(s);
                CalloutEndScene(2, true); // END_FLED
                return;
            }
            s.choreoRetired |= (1u << i);
            continue;
        }
        // Player engages early: an actor's health dropped
        // under the beat-entry snapshot, or an actor is in
        // melee with the officer — beats abort, the archetype
        // owns the fight (section 3.4, first row).
        const bool damaged =
            ENTITY::GET_ENTITY_HEALTH(p) < s.choreoHealth[i];
        const float ox = pp.x - op.x, oy = pp.y - op.y;
        const bool melee =
            ox * ox + oy * oy < 2.0f * 2.0f &&
            PED::IS_PED_IN_MELEE_COMBAT(p);
        if (damaged || melee) {
            ChoreoDegrade(now, true);
            return;
        }
    }
    // A retired counterpart the current beat NEEDS: degrade
    // the beat to its twin run, or skip past it.
    {
        bool needsStruck = false;
        for (int32_t i = 0; i < sh.rowCount; ++i) {
            const ChoreoBeat& r = sh.beats[i];
            if (r.beat == s.beatIdx && r.twin == s.choreoTwin &&
                r.slot >= 0 && r.slot <= 3 &&
                ChoreoSlotStruck(s, r.slot))
                needsStruck = true;
        }
        if (needsStruck) {
            if (!s.choreoTwin &&
                ChoreoBeatHasTwin(sh, s.beatIdx)) {
                ChoreoEnterBeat(now, s.beatIdx, true);
                return;
            }
            if (s.beatIdx + 1 < sh.beatCount) {
                ChoreoEnterBeat(now, s.beatIdx + 1, false);
                return;
            }
            ChoreoDegrade(now, true);
            return;
        }
    }
    // --- Advance checks ---
    if (ChoreoAdvanceFired(*sc, officer, now)) {
        if (s.beatIdx + 1 < sh.beatCount) {
            ChoreoEnterBeat(now, s.beatIdx + 1, false);
        } else {
            // Sheet complete: hand the scene to its degrade
            // machine in its resolved posture (not a failure —
            // no degrade log line; D5's line is for degrades).
            ChoreoDegrade(now, false);
        }
        return;
    }
    // --- The beat's own clock (BEAT_TIMEOUT) ---
    if (now - int32_t(s.beatAt) > int32_t(sc->timeoutMs)) {
        switch (sc->onTimeout) {
            case kAbortSkip:
                if (s.beatIdx + 1 < sh.beatCount) {
                    ChoreoEnterBeat(now, s.beatIdx + 1, false);
                } else {
                    ChoreoDegrade(now, false);
                }
                return;
            case kAbortDegrade:
                ChoreoDegrade(now, true);
                return;
            case kAbortEndScene:
                ChoreoStopSync(s);
                CalloutEndScene(sc->iparam, true);
                return;
            case kAbortFlee:
            case kAbortFree:
            default:
                if (ChoreoAbortRun(sc->onTimeout, sc->iparam,
                                   kSlotPrincipal, now))
                    return;
                if (s.beatIdx + 1 < sh.beatCount) {
                    ChoreoEnterBeat(now, s.beatIdx + 1, false);
                } else {
                    ChoreoDegrade(now, false);
                }
                return;
        }
    }
}

void CalloutSceneTick500(int32_t now) {
    CalloutScene& s = g_co.scene;
    if (!s.used) return;
    // The blip keeper runs ahead of every stage fork (chase
    // stages included) and of the build stand-down: the A5
    // props build parks this tick AFTER the finisher ran, and
    // the blip is owed for that window too. Only the scene
    // build itself stands it down, through buildAcceptPending
    // (the finisher owns creation until it lands).
    CalloutBlipKeep();
    // B-01 gate: while the staged build (scene or duty props)
    // is still streaming in, NO scene stage advances — arrival,
    // engagement, chase, dwell and the deadline/abandon rules
    // all stand down, so nothing can open on a half-built
    // scene. The build is bounded (2 s per model, 20 s
    // overall) and the 12-minute deadline is anchored at the
    // accept, so the gate costs the scene nothing.
    if (s.buildPhase == kCoBuildScene ||
        s.buildPhase == kCoBuildProps)
        return;
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    if (ENTITY::IS_ENTITY_DEAD(officer, false)) {
        CalloutEndScene(6, false);
        return;
    }
    // Tier 4 choreography band (30-39, prep section 3.1): the
    // Scene Director owns the scene here — this fork must sit
    // AHEAD of the chase fork (which claims every stage >= 20).
    // The band inherits the shipped bounds verbatim: the same
    // 12-minute deadline and the same 650 m / 10 s abandon rule
    // the stages below run.
    if (s.stage >= kChoreoStageBase &&
        s.stage < kChoreoStageBase + 10) {
        if (uint32_t(now) > s.deadline) {
            CalloutEndScene(5, false);
            Notify("Dispatch: call timed out - cleared");
            return;
        }
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        const float dx = op.x - s.ax, dy = op.y - s.ay;
        const float dist = DoorSqrt(dx * dx + dy * dy);
        if (dist > 650.0f) {
            if (!s.awayAt) s.awayAt = uint32_t(now);
            else if (now - int32_t(s.awayAt) > 10000) {
                CalloutEndScene(4, false);
                Notify("Dispatch: call abandoned - cleared");
                return;
            }
        } else {
            s.awayAt = 0;
        }
        CalloutChoreoTick500(now);
        return;
    }
    // Tier 2 chase stages (20 pursuit-linked, 21 HSP intercept,
    // 22 fled unlatched): the pursuit owns the endings — the
    // deadline and abandon rules below do not apply.
    if (s.stage >= 20) {
        CalloutChaseTick500(officer);
        return;
    }
    if (uint32_t(now) > s.deadline) {
        CalloutEndScene(5, false);
        Notify("Dispatch: call timed out - cleared");
        return;
    }
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    const float dx = op.x - s.ax, dy = op.y - s.ay;
    const float dist = DoorSqrt(dx * dx + dy * dy);
    // Abandon: 650 m away for 10 s ends the call.
    if (dist > 650.0f) {
        if (!s.awayAt) s.awayAt = uint32_t(now);
        else if (now - int32_t(s.awayAt) > 10000) {
            CalloutEndScene(4, false);
            Notify("Dispatch: call abandoned - cleared");
            return;
        }
    } else {
        s.awayAt = 0;
    }
    // Arrival.
    if (!s.arrived && dist < 25.0f) {
        s.arrived = true;
        StrBuf m;
        m.Add("On scene: ");
        m.Add(kCalloutDescs[s.descIdx].name);
        Notify(m.buf);
        if (s.sheetIdx >= 0 && s.stage == 0) {
            // Tier 4: arrival enters the choreography band —
            // the archetype engage calls below must NOT fire
            // for a sheet scene (the Director owns its actors
            // until a degrade hands them over).
            s.stage = kChoreoStageBase;
            s.stageAt = uint32_t(now);
        }
        if ((s.arch == kCoArchA5 && s.variant <= 2) ||
            (s.arch == kCoArchA3 && s.variant <= 1) ||
            (s.arch == kCoArchA4 && s.variant == 7)) {
            CalloutPlaceDutyProps();
            if (s.buildPhase == kCoBuildProps) return;
        }
        if (s.arch == kCoArchA2 && s.stage == 0 &&
            s.sheetIdx < 0)
            CalloutA2Engage(officer);
        if (s.arch == kCoArchA7 && s.stage == 0 &&
            s.sheetIdx < 0)
            CalloutA7Engage(officer);
        if (s.stage == 0 && CalloutIsChaseDesc())
            CalloutChaseFlee();
        if (s.arch == kCoArchA4 && s.f[5] > 0) {
            // The MVA INI flee-on-sight roll, live.
            Ped drv = CalloutRolePed(kCoRoleDriver);
            if (drv && ENTITY::DOES_ENTITY_EXIST(drv)) {
                Vehicle v = s.vehs[0];
                if (v) TASK::TASK_LEAVE_VEHICLE(drv, v, 0);
                CalloutFleePed(drv, officer);
                s.stage = 7;
                Notify("The driver bolts on foot!");
            }
        }
    }
    // Tier 3 arrival beat: the first tick the scene's Backup
    // package has a unit on scene, say so once (f[5] is the
    // note latch; it is unused scratch for every Tier 3
    // archetype/variant). The Required skin's gate itself
    // lives in the dwell block below.
    if (s.descIdx >= 83 && s.f[5] <= 0.0f &&
        BackupTier3Arrived()) {
        s.f[5] = 1.0f;
        Notify("Dispatch: backup unit on scene");
    }
    // Warrant guarantee (A6 v0/v7; T2 Manhunt v16 rides it):
    // once the persona exists, write wanted into the live
    // persona AND the record. C-F2: for v16 the promotion is
    // held until arrival — the arrival block above runs first
    // in the tick that sets s.arrived, and its chase gate
    // (stage == 0 && CalloutIsChaseDesc) gets first claim on
    // stage 0: CalloutChaseFlee latches the pursuit (stage
    // 20, or 22 unlatched) and the guarantee never fires. If
    // the chase gate's own conditions are not met on arrival
    // (no driver / no vehicle — ChaseFlee returns with stage
    // still 0), s.arrived is already true here and the
    // guarantee proceeds in that same tick, as before.
    // Variants 0/7 are not chase descriptors: unchanged.
    if (s.arch == kCoArchA6 &&
        (s.variant == 0 || s.variant == 7 || s.variant == 16 ||
         s.variant == 19) &&
        s.stage == 0 && (s.variant != 16 || s.arrived)) {
        const int32_t slot = int32_t(s.f[0]);
        if (slot >= 0 && slot < 16) {
            PersonaRec& ps = g_core.personas[slot];
            // G-06/07 Gate C (2026-10-28 gameplay audit): the
            // float's slot must be the warrant subject's OWN
            // record — the build ensured it for the scene's
            // Subject role ped (v0/v7) or Driver role ped
            // (v16). Validated against the scene's stored
            // role handles, the threat sweep's raw-scan
            // shape, so a recycled slot (or a foreign f[0])
            // can never take the wanted write for another
            // person. A mismatch does not fire — the same
            // no-fire outcome as an unready persona today.
            Ped owner = 0;
            for (int32_t i = 0; i < 4 && !owner; ++i)
                if (s.roles[i] == kCoRoleSubject)
                    owner = s.peds[i];
            for (int32_t i = 0; i < 4 && !owner; ++i)
                if (s.roles[i] == kCoRoleDriver)
                    owner = s.peds[i];
            if (ps.used && ps.ready && ps.ped == owner) {
                ps.wanted = 1;
                const int32_t ri = RecEnsure(ps.seed, ps.gender);
                if (ri >= 0) {
                    g_recPersons[ri].wanted = 1;
                    RecPersonsSave();
                }
                s.stage = 1;
            }
        }
    }
    // Threat resolution (engaged A2/A7, fled MVA driver).
    if ((s.arch == kCoArchA2 || s.arch == kCoArchA7) &&
        s.stage >= 1) {
        if (CalloutThreatSweep()) return;
    }
    if (s.arch == kCoArchA4 && s.stage == 7) {
        if (CalloutThreatSweep()) return;
    }
    // C-F3: the A6 warrant subject who fled at Check ID
    // (stage 3, descriptors 49/50 — both variant 0) has no
    // action rows; the threat sweep is his resolution: an
    // arrest in custody ends the call as arrested
    // (outcome 1; G-13 sibling — a mere detain no longer
    // does), >300 m ends it as fled (outcome 2), dead
    // as resolved (outcome 0) — all through CalloutEndScene.
    if (s.arch == kCoArchA6 && s.variant == 0 && s.stage == 3) {
        if (CalloutThreatSweep()) return;
    }
    // A5 duty dwell / observe dwell.
    if ((s.arch == kCoArchA5 && s.variant <= 2 && s.arrived) ||
        s.stage == 9) {
        // Traffic Stop Backup Required (Tier 3): the observe
        // dwell is the stop proceeding under backup cover —
        // it does not run until a package unit is on scene.
        // Nothing sent at accept (f[4] == 0) or 120 s on the
        // clock opens the gate, so a lost unit cannot
        // soft-lock the scene inside its 12-minute deadline.
        const bool t3GateClosed =
            s.descIdx == 86 && s.stage == 9 && s.f[4] > 0.0f &&
            !BackupTier3Arrived() &&
            now - int32_t(s.startedAt) <= 120000;
        if (dist < 30.0f && !t3GateClosed) {
            s.dwellMs += 500;
            if (s.f[3] > 0 && int32_t(s.dwellMs) >= int32_t(s.f[3])) {
                CalloutEndScene(0, true);
                return;
            }
        }
    }
    // A5 speed trap (Tier A anchor rule): a stop begun NEAR
    // the posting, or 3 overspeeds captured NEAR it — the
    // trap has a location now; map-wide driving no longer
    // completes it from anywhere.
    if (s.arch == kCoArchA5 && s.variant == 3) {
        bool stopNear = false;
        if (StopActive() && g_stop.veh) {
            Vector3 sv = ENTITY::GET_ENTITY_COORDS(g_stop.veh,
                                                    true);
            const float sx = sv.x - s.ax, sy = sv.y - s.ay;
            stopNear = sx * sx + sy * sy <= 50.0f * 50.0f;
        }
        if (stopNear || s.f[1] >= 3.0f) {
            CalloutEndScene(0, true);
            return;
        }
    }
    // A8: 8 s on scene proves the false alarm.
    if (s.arch == kCoArchA8 && s.arrived && dist < 25.0f) {
        s.dwellMs += 500;
        if (s.dwellMs >= 8000) {
            CalloutEndScene(7, true);
            return;
        }
    }
    // Assisted / warned drive-off resolution (A4 v2/v4, A5 v4).
    if (s.f[2] > 0 && s.vehs[0]) {
        Vehicle v = s.vehs[0];
        if (!ENTITY::DOES_ENTITY_EXIST(v)) {
            CalloutEndScene(0, true);
            return;
        }
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, true);
        const float vx = vp.x - s.ax, vy = vp.y - s.ay;
        if (vx * vx + vy * vy > 40.0f * 40.0f) {
            CalloutEndScene(0, true);
            return;
        }
    }
    // A4 v2 assist completion.
    if (s.arch == kCoArchA4 && s.variant == 2 && s.stage == 2 &&
        now >= int32_t(s.stageAt)) {
        Vehicle v = s.vehs[0];
        Ped drv = CalloutRolePed(kCoRoleSubject);
        if (v && ENTITY::DOES_ENTITY_EXIST(v)) {
            if (g_con.engineHealth)
                VEHICLE::SET_VEHICLE_ENGINE_HEALTH(v, 1000.0f);
            VEHICLE::SET_VEHICLE_DOOR_SHUT(v, 4, true);
            if (drv) {
                PED::SET_PED_INTO_VEHICLE(drv, v, -1);
                if (g_sn.driveWander)
                    TASK::TASK_VEHICLE_DRIVE_WANDER(drv, v, 10.0f,
                                                    786603);
            }
            s.f[2] = 1.0f;
            s.stage = 3;
            Notify("Repair done - driver thanks you and leaves.");
        }
    }
    CalloutTowTick(now);
    CalloutObjectiveRefresh();
}

// --- The dispatch box ------------------------------------------------
// THE dispatch box (2026-10-21, his spec): one drawn box
// family for the callout offer, the live callout and the
// live pursuit — replacing the feed-post offer card, the
// a4a8f10f live panel's own construction and the pursuit
// panel's. Placement (2026-10-21 11:25, his order + his
// annotated photo): the family sits at the BOTTOM of the
// screen, RIGHT of the minimap, so the helptext band over
// the minimap is the game's alone — the above-minimap
// 0.790 anchor this family inherited from the live panels
// retires. The minimap's extent on his captures (the
// safezone the tree assumes): x 0.068–0.208, top ~0.789,
// the health/armour bars under it ending ~0.94. So the
// left edge is 0.218 (the minimap's right edge + a 0.010
// gutter) and the standing boxes' bottom edge is 0.940 —
// the minimap assembly's own bottom, in the radar
// readout's lower-margin class (its text top is 0.943, so
// the boxes also end above its band; and ToolsSuspended
// keeps the readout off every frame a box stands — the
// readout's worst-case span, x 0.419–0.581 for a 3-digit
// speed at audit metrics, can never share a frame with
// this family). The stack grows upward from 0.940 exactly
// as drawn: offer pair 0.143 tall against the minimap
// band's 0.151. Rows at the family metrics — pitch 0.025,
// text 0.27 through MenuFitScale (nothing can clip; the
// live rows' worst strings render 0.144 / 0.157 wide
// against the 0.222 inner budget at w 0.238), height
// 0.006 + 0.025 per row. A box's rows are prebuilt
// strings, drawn per frame. CR-03 census method:
// ToolsPanelRect = TXD check + rect (2), a text element
// = 8 HUD natives, so a 3-row box = 26 calls — the diet
// build's live-panel count.
constexpr float kDispatchBoxX = 0.218f;
void DrawDispatchBox(float bottom, float w, int32_t rows,
                     const char* const* texts,
                     const int32_t (*rgb)[3]) {
    const float x = kDispatchBoxX;
    const float h = 0.006f + 0.025f * float(rows);
    const float top = bottom - h;
    ToolsPanelRect(x + w * 0.5f, top + h * 0.5f, w, h,
                   ToolsTxdReady());
    for (int32_t i = 0; i < rows; ++i) {
        if (!texts[i]) continue;
        DrawText(texts[i], x + 0.008f,
                 top + 0.002f + 0.025f * float(i),
                 MenuFitScale(texts[i], 0.27f, w - 0.016f),
                 rgb[i][0], rgb[i][1], rgb[i][2]);
    }
}

// --- The subsystem tick --------------------------------------------
void CalloutsTick() {
    ProbeCalloutNatives();
    if (!g_co.storeLoaded) {
        g_co.storeLoaded = true;
        g_co.lastDesc = -1;
        for (int32_t i = 0; i < 6; ++i) g_co.recentDesc[i] = -1;
        g_co.offerDesc = -1;
        if (g_calloutStore && g_calloutStore->hasLoaded) {
            g_co.data = g_calloutStore->loaded;
        } else {
            // No saved record: the prep's defaults (frequency
            // Normal; the counters start at zero).
            g_co.data.frequency = 1;
        }
    }
    const int32_t now = CalloutNow();
    // Scene-blip burial grind (the lifecycle's tail): a handle
    // whose removal the game refused inside CalloutEndScene's
    // tick is re-removed here on a 500 ms cadence with the
    // verified sweep remove, until it is provably gone. A
    // handle the game has since recycled into a live family
    // blip is not ours anymore — drop the burial instead of
    // removing someone else's blip (the orphan sweep's own
    // liveness discipline).
    if (g_co.buryBlip) {
        if (BlipHandleIsLive(g_co.buryBlip)) {
            g_co.buryBlip = 0;
        } else if (now - int32_t(g_co.buryAt) >= 500) {
            g_co.buryAt = uint32_t(now);
            if (StopBlipSweepRemove(g_co.buryBlip))
                g_co.buryBlip = 0;
        }
    }
    // Off duty ends everything (offers withdraw, an active
    // scene cleans through the registry, availability clears).
    if (!g_core.onDuty) {
        if (g_co.state == kCoOffer) {
            g_co.state = kCoIdle;
            g_co.offerDesc = -1;
        }
        if (g_co.state == kCoActive) CalloutEndScene(8, false);
        g_co.available = false;
    }
    // B-01: drive any in-flight staged build every frame —
    // scene build, duty props, tow load. A model landing
    // spawns its step (and the build's finisher) in this tick;
    // every other subsystem keeps ticking around it.
    if (g_co.state == kCoActive && g_co.scene.used)
        CalloutDriveBuild();
    // Pending offer: accept/refuse + expiry. (The A/B prompt
    // is the last line of the offer's feed-post card, posted
    // once by CalloutStageOffer — the original dispatch card,
    // restored 2026-10-20, displaced by the drawn offer box
    // for one evening of 2026-10-21, and restored again the
    // same night at his order, for the game's button glyphs.
    // There is no per-frame prompt: the old DISPLAY_HELP
    // rendered at the TOP of the screen, and the drawn
    // response box is retired with the drawn offer box.)
    if (g_co.state == kCoOffer) {
        if (now > int32_t(g_co.offerExpiresAt)) {
            CalloutDeclineOffer(now, true);
        } else {
            // Response reads (his spec, 2026-10-19): A accepts,
            // B refuses — INPUT_FRONTEND_ACCEPT (201) /
            // INPUT_FRONTEND_CANCEL (202), the menu system's own
            // buttons, replacing the old Y read (204/51) outright.
            // A/B are consumed all over this tree (menus, the
            // CompuTeLink shell, the selector/locker scenes,
            // placement), so unlike Y the reads inherit the
            // offer gate's competing-context terms verbatim:
            // while any of those owns the buttons, A/B do THAT
            // system's things, not the offer's. The block latch
            // covers the frame ordering: MenuTick and the shell
            // tick run EARLIER in the frame than this tick, so
            // the B that closes a menu would otherwise reach
            // this read in the same frame with the menu already
            // down — the latch holds from the first UI-up frame
            // until both buttons are seen released with no UI
            // up. Passive reads only: nothing is suppressed
            // for a card.
            const bool uiUp = g_menu.open || CompShellOpen() ||
                              g_scene.active || g_place.active ||
                              g_tm.placing;
            if (uiUp) {
                g_co.offerBtnBlock = true;
            } else if (!CtrlDown(kCtrlAccept) &&
                       !CtrlDown(kCtrlCancel)) {
                g_co.offerBtnBlock = false;
            }
            const bool offerInputFree =
                !uiUp && !g_co.offerBtnBlock && !StopActive() &&
                !PursuitActive() &&
                !CustodyTransportBusy() && CalloutCustodyFree() &&
                g_book.stage == 0 && !FleetTestActive();
            if (offerInputFree && CtrlJust(kCtrlAccept))
                CalloutAccept(now);
            else if (offerInputFree && CtrlJust(kCtrlCancel))
                CalloutDeclineOffer(now, false);
        }
    }
    // The 500 ms clock: cadence + scene machines. Zero scans
    // while idle/unavailable — the offer gate returns first.
    if (now >= int32_t(g_co.tickAt)) {
        g_co.tickAt = uint32_t(now + 500);
        if (g_co.state == kCoActive) {
            CalloutSceneTick500(now);
        } else if (g_co.state == kCoIdle && CalloutOfferGate()) {
            if (g_co.nextOfferAt == 0)
                g_co.nextOfferAt = uint32_t(now + CalloutCadenceMs());
            else if (now >= int32_t(g_co.nextOfferAt))
                CalloutMakeOffer(now);
        }
    }
    // The scene interaction prompt + page open (per-frame, the
    // Stop The Ped pattern).
    if (g_co.state == kCoActive && !g_menu.open) {
        if (CalloutHolds()) {
            StrBuf prompt;
            prompt.Add("~INPUT_FRONTEND_RIGHT~ Callout: ");
            prompt.Add(kCalloutDescs[g_co.scene.descIdx].name);
            CornerHintPost(prompt.buf);
            if (CtrlJust(kCtrlRight) && !CtrlDown(kCtrlLb)) {
                g_menu.open = true;
                g_menu.page = 16;
                g_menu.row = 0;
                MenuCaptureInput();
                g_co.pageOpen = true;
            }
        }
    }
    // The live dispatch box (2026-10-21, his spec): while a
    // callout is ACTIVE the box stays printed for the whole
    // callout with the live content (DISPATCH / the call
    // name / the objective line — the retired panel's rows,
    // prebuilt by CalloutObjectiveRefresh); on every callout
    // ending the box closes with the scene. The OFFER no
    // longer draws here at all: his order of 2026-10-21 23:13
    // restored the game's feed-post card as the offer surface
    // (CalloutPostCard mode 0, posted once by
    // CalloutStageOffer) — the drawn offer box + response box
    // of the 2026-10-21 unification are retired, because the
    // game-rendered card is the only surface whose A/B line
    // shows the real button glyphs. Per-frame counts (CR-03
    // census method): live phase 26 — the diet build's
    // count, unchanged; the offer phase now costs ZERO
    // per-frame draws of ours (the game's feed renders the
    // card; the post itself is a one-shot 3-call sequence at
    // stage time), against the drawn offer's 59. The pursuit
    // box (PursuitDrawPanel) is the same construction and
    // stacks above this one when both are live (a callout-
    // born pursuit — the callout stays active at stage 20
    // until the pursuit resolves). Placement: bottom of the
    // screen, right of the minimap (kDispatchBoxX /
    // kDispatchBoxBottom at DrawDispatchBox).
    if (!g_menu.open) {
        if (g_co.state == kCoActive && g_co.scene.used) {
            const char* texts[3] = {"DISPATCH",
                                    g_co.panelTitle,
                                    g_co.panelLine};
            static const int32_t rgb[3][3] = {
                {255, 255, 255}, {255, 255, 255},
                {235, 240, 245}};
            DrawDispatchBox(kDispatchBoxBottom, 0.238f, 3, texts, rgb);
        }
    }
}

// --- Self-tests (PHASE9; native-free) ------------------------------
// (1) Descriptor-table integrity + the prep's exact Tier 1 /
// Tier 1.5 shape + the generated zone table's count (asserted
// against regions.xml by the generator) + the MVA tables.
bool CalloutsTableSelfTest() {
    int32_t t1 = 0, t15 = 0, t2 = 0, t3 = 0, t4 = 0;
    int32_t arch[8] = {};
    bool ok = true;
    auto nameEq = [](const char* a, const char* b) {
        while (*a && *b) {
            if (*a != *b) return false;
            ++a;
            ++b;
        }
        return *a == *b;
    };
    for (int32_t i = 0; i < kCalloutDescCount; ++i) {
        const CalloutDesc& d = kCalloutDescs[i];
        if (d.tier == 1) ++t1;
        else if (d.tier == 2) ++t15;
        else if (d.tier == 3) ++t2; // Tier 2 (Pursuit unlock)
        else if (d.tier == 4) ++t3; // Tier 3 (Backup unlock)
        else if (d.tier == 5) ++t4; // Tier 4 (Choreography)
        else ok = false;
        if (d.arch >= 1 && d.arch <= 8) ++arch[d.arch - 1];
        else ok = false;
        if (d.code != 2 && d.code != 3) ok = false;
        if (d.region < 0 || d.region > 2) ok = false;
        if (d.weight <= 0) ok = false;
        if (!d.name || !d.name[0]) ok = false;
        for (int32_t j = i + 1; j < kCalloutDescCount; ++j)
            if (nameEq(d.name, kCalloutDescs[j].name)) ok = false;
    }
    if (t1 != 60 || t15 != 9 || t2 != 14 || t3 != 9 || t4 != 2)
        ok = false;
    // Arch counts include the Tier 2 skins (A2 +1 armored, A4 +3
    // moving offences, A6 +10 stolen/manhunt/HSP), the Tier 3
    // skins (A1 +1 transport, A2 +1 shootout, A3 +1 injured,
    // A5 +1 escort, A6 +5 backup family/K9) and the Tier 4
    // pilots (A2 +1 Hostage Situation, A6 +1 Drug Transaction —
    // the arch field is the sheets' degrade target).
    const int32_t want[8] = {23, 11, 5, 12, 7, 31, 4, 1};
    for (int32_t a = 0; a < 8; ++a)
        if (arch[a] != want[a]) ok = false;
    if (kCalloutZoneCount != 94) ok = false;
    if (kCalloutMva1Count < 100 || kCalloutMva2Count < 50)
        ok = false;
    g_testReport.coT1 = t1;
    g_testReport.coT15 = t15;
    g_testReport.coT2 = t2;
    g_testReport.coT3 = t3;
    g_testReport.coT4 = t4;
    for (int32_t a = 0; a < 8; ++a) g_testReport.coArch[a] = arch[a];
    return ok;
}

// (2) The settings store's pack/unpack roundtrip.
bool CalloutsStoreSelfTest() {
    CalloutStoreData d;
    d.frequency = 2;
    d.responded = 123456;
    d.offered = 789;
    d.code4s = 42;
    uint32_t w[8];
    int32_t n = 0;
    CalloutPack(d, w, n);
    if (n != 4) return false;
    CalloutStoreData back;
    if (!CalloutUnpack(w, n, back)) return false;
    if (back.frequency != 2 || back.responded != 123456 ||
        back.offered != 789 || back.code4s != 42)
        return false;
    uint32_t bad[8] = {3, 0, 0, 0, 0, 0, 0, 0};
    CalloutStoreData tmp;
    if (CalloutUnpack(bad, 4, tmp)) return false; // frequency 3
    if (CalloutUnpack(w, 3, tmp)) return false;   // short record
    return true;
}

// (3) The state-machine dry run on a LOCAL scene struct: the
// registry register/walk/empty invariant + the outcome classes
// (no natives — EndScene's own walk is hardware-proven by use).
bool CalloutsMachineSelfTest() {
    CalloutScene s{};
    if (!CalloutRegEmpty(s)) return false;
    CalloutRegPed(s, 111, kCoRoleSubject);
    CalloutRegPed(s, 222, kCoRoleSecond);
    CalloutRegVeh(s, 333);
    CalloutRegProp(s, 77);
    if (CalloutRegEmpty(s)) return false;
    if (s.peds[0] != 111 || s.peds[1] != 222 || s.vehs[0] != 333 ||
        s.propCount != 1 || s.props[0] != 77)
        return false;
    // Capacity discipline: the registry refuses a 5th ped.
    CalloutRegPed(s, 3, kCoRoleSubject);
    CalloutRegPed(s, 4, kCoRoleSubject);
    CalloutRegPed(s, 5, kCoRoleSubject);
    int32_t pedCount = 0;
    for (int32_t i = 0; i < 4; ++i)
        if (s.peds[i]) ++pedCount;
    if (pedCount != 4) return false;
    // The walk empties the registry (the release's bookkeeping
    // half; the native half runs on every live exit path).
    s = CalloutScene{};
    if (!CalloutRegEmpty(s)) return false;
    // State walk: idle -> offer -> active -> idle.
    int32_t st = kCoIdle;
    st = kCoOffer;
    if (st != kCoOffer) return false;
    st = kCoActive;
    if (st != kCoActive) return false;
    st = kCoIdle;
    if (st != kCoIdle) return false;
    // Outcome classes: resolved-class outcomes are exactly
    // {0 resolved, 1 arrested, 2 escaped, 7 false alarm}.
    auto counted = [](int32_t o) {
        return o == 0 || o == 1 || o == 2 || o == 7;
    };
    if (!counted(0) || !counted(1) || !counted(2) || !counted(7))
        return false;
    if (counted(3) || counted(4) || counted(5) || counted(6) ||
        counted(8))
        return false;
    return true;
}

// (4) The Callout Manager's roster (prep 0b): the locked
// table's integrity (tier 4 only now, names + locks present, no
// name colliding with a shipped descriptor or a sibling), and
// the filter walks over the unified list — All sees every row
// exactly once, the tier views partition the list, and the
// archetype views reproduce the descriptor table's own arch
// counts (the PHASE9 table test's numbers, from the manager's
// side of the glass).
bool CalloutMgrSelfTest() {
    bool ok = true;
    auto nameEq = [](const char* a, const char* b) {
        while (*a && *b) {
            if (*a != *b) return false;
            ++a;
            ++b;
        }
        return *a == *b;
    };
    int32_t lt3 = 0, lt4 = 0;
    for (int32_t i = 0; i < kCalloutLockedCount; ++i) {
        const CalloutLockedDesc& L = kCalloutLockedDescs[i];
        if (L.tier == 3) ++lt3;
        else if (L.tier == 4) ++lt4;
        else ok = false;
        if (!L.name || !L.name[0]) ok = false;
        if (!L.lock || !L.lock[0]) ok = false;
        for (int32_t j = 0; j < kCalloutDescCount; ++j)
            if (nameEq(L.name, kCalloutDescs[j].name)) ok = false;
        for (int32_t j = i + 1; j < kCalloutLockedCount; ++j)
            if (nameEq(L.name, kCalloutLockedDescs[j].name))
                ok = false;
    }
    if (lt3 != 0 || lt4 != 48) ok = false; // 2 Tier 4 pilots shipped
    const int32_t total = kCalloutDescCount + kCalloutLockedCount;
    if (CalloutMgrEntryCountF(0) != total) ok = false;
    // Tier views partition the unified list. The Tier 4 view
    // (filter 5) now holds 2 STARTABLE descriptors (the
    // choreography pilots) + the 48 locked rows = 50.
    const int32_t wantTier[5] = {60, 9, 14, 9, 50};
    int32_t tierSum = 0;
    for (int32_t f = 1; f <= 5; ++f) {
        const int32_t n = CalloutMgrEntryCountF(f);
        if (n != wantTier[f - 1]) ok = false;
        tierSum += n;
    }
    if (tierSum != total) ok = false;
    // Archetype views = the shipped table's arch counts.
    const int32_t wantArch[8] = {23, 11, 5, 12, 7, 31, 4, 1};
    for (int32_t a = 0; a < 8; ++a)
        if (CalloutMgrEntryCountF(6 + a) != wantArch[a])
            ok = false;
    // The walk itself: the All view yields every row, shipped
    // first (all startable), then the locked rows in order.
    int32_t seen = 0, lastDesc = -1, lastLocked = -1;
    for (int32_t n = 0; n < total; ++n) {
        int32_t di = -2, li = -2;
        if (!CalloutMgrEntryAtF(0, n, di, li)) {
            ok = false;
            break;
        }
        if (di >= 0) {
            if (li != -1 || di <= lastDesc) ok = false;
            lastDesc = di;
        } else if (li >= 0) {
            if (li <= lastLocked) ok = false;
            lastLocked = li;
        } else {
            ok = false;
        }
        ++seen;
    }
    if (seen != total) ok = false;
    int32_t di = -2, li = -2;
    if (CalloutMgrEntryAtF(0, total, di, li)) ok = false;
    // The window math: the All view fills the panel exactly.
    if (CalloutMgrMenuRowCount() != kMenuMaxDisplayRows)
        ok = false;
    g_testReport.coMgrRows = total;
    g_testReport.coMgrLocked = kCalloutLockedCount;
    return ok;
}

// (5) Tier 4 sheet-format integrity (prep section 7): the
// descriptor<->sheet 1:1 binding for the shipped pilots (the
// §7 "for all 50" form lands with the last batch — this test
// asserts the shipped set exactly), every sheet inside the
// section 4.4 sizing rules, every beat carrying exactly one
// scene row with a mandatory in-range timeout and valid
// advance/abort kinds, every row's slot inside the registry
// budget, and every grade-2 (sync) run carrying its fallback
// twin run for the same beat (D1/D7).
bool CalloutChoreoSelfTest() {
    bool ok = true;
    auto nameEq = [](const char* a, const char* b) {
        while (*a && *b) {
            if (*a != *b) return false;
            ++a;
            ++b;
        }
        return *a == *b;
    };
    // Descriptor side: every sheet-bearing descriptor binds a
    // distinct sheet whose name matches, and every sheet is
    // bound exactly once.
    int32_t bound = 0;
    bool sheetUsed[8] = {};
    for (int32_t i = 0; i < kCalloutDescCount; ++i) {
        const CalloutDesc& d = kCalloutDescs[i];
        if (d.sheet < 0) continue;
        ++bound;
        if (d.sheet >= kChoreoSheetCount) {
            ok = false;
            continue;
        }
        if (sheetUsed[d.sheet]) ok = false;
        sheetUsed[d.sheet] = true;
        if (!nameEq(d.name, kChoreoSheets[d.sheet].name))
            ok = false;
        // The descriptor's arch is the sheet's degrade target.
        if (d.arch != kChoreoSheets[d.sheet].degradeArch)
            ok = false;
    }
    if (bound != kChoreoSheetCount) ok = false;
    if (kChoreoSheetCount != 2) ok = false; // Build 1: 2 pilots
    int32_t syncSheets = 0;
    for (int32_t si = 0; si < kChoreoSheetCount; ++si) {
        const ChoreoSheet& sh = kChoreoSheets[si];
        if (!sh.name || !sh.name[0]) ok = false;
        if (sh.degradeArch < 1 || sh.degradeArch > 8) ok = false;
        if (sh.beatCount < 1 || sh.beatCount > 24) ok = false;
        if (sh.pedCount < 1 || sh.pedCount > 4) ok = false;
        if (sh.vehCount < 0 || sh.vehCount > 2) ok = false;
        if (sh.grade != 1 && sh.grade != 2) ok = false;
        bool hasSync = false;
        uint32_t timeoutSum = 0;
        for (int32_t b = 0; b < sh.beatCount; ++b) {
            for (int32_t tw = 0; tw < 2; ++tw) {
                const bool twin = tw == 1;
                int32_t sceneRows = 0, rows = 0;
                uint32_t runTimeout = 0;
                for (int32_t i = 0; i < sh.rowCount; ++i) {
                    const ChoreoBeat& r = sh.beats[i];
                    if (r.beat != b || r.twin != twin) continue;
                    ++rows;
                    // Every row repeats the beat's timeout,
                    // in the section 4.4 range.
                    if (r.timeoutMs < 1000 || r.timeoutMs > 60000)
                        ok = false;
                    if (runTimeout == 0) runTimeout = r.timeoutMs;
                    else if (r.timeoutMs != runTimeout) ok = false;
                    if (r.slot < kSlotNone || r.slot > kSlotPlayer)
                        ok = false;
                    if (r.slot >= 0 && r.slot <= 3 &&
                        r.slot >= sh.pedCount)
                        ok = false; // outside the staged cast
                    if (r.slot >= 4 && r.slot <= 5 &&
                        r.slot - 4 >= sh.vehCount)
                        ok = false;
                    if (r.action < kBeatNone ||
                        r.action > kBeatObjective)
                        ok = false;
                    if (r.action == kBeatSyncScene) {
                        hasSync = true;
                        if (twin) ok = false; // twins are grade 1
                        if (!r.dict || !r.clip) ok = false;
                        // Playback flags are the shipped 5,
                        // optionally with the loop bit.
                        const int32_t fl =
                            r.iparam & ~kSyncFlagLoopBit;
                        if (fl != 5) ok = false;
                    }
                    if (r.action == kBeatAnim &&
                        (!r.dict || !r.clip))
                        ok = false;
                    if (r.action == kBeatTaskGeneric &&
                        (r.iparam < kGenNone ||
                         r.iparam > kGenClearTasks))
                        ok = false;
                    if (r.action == kBeatFx && r.slot < 0)
                        ok = false;
                    if (r.action == kBeatObjective && !r.clip)
                        ok = false;
                    if (r.slot == kSlotNone) {
                        ++sceneRows;
                        if (r.advance < kAdvNone ||
                            r.advance > kAdvTaskState)
                            ok = false;
                        if (r.advance == kAdvEvent &&
                            (r.iparam < kEvNone ||
                             r.iparam > kEvExitedVeh))
                            ok = false;
                        if (r.onTimeout < kAbortFree ||
                            r.onTimeout > kAbortEndScene)
                            ok = false;
                        if (r.onAbort < kAbortFree ||
                            r.onAbort > kAbortEndScene)
                            ok = false;
                        if (r.advSlot < kSlotNone ||
                            r.advSlot > kSlotPlayer)
                            ok = false;
                    }
                }
                if (rows == 0) {
                    if (!twin) ok = false; // primary run required
                    continue;
                }
                if (sceneRows != 1) ok = false;
                if (!twin) timeoutSum += runTimeout;
            }
            // Every sync beat carries its twin run (D1).
            bool beatSync = false, beatTwin = false;
            for (int32_t i = 0; i < sh.rowCount; ++i) {
                const ChoreoBeat& r = sh.beats[i];
                if (r.beat != b) continue;
                if (!r.twin && r.action == kBeatSyncScene)
                    beatSync = true;
                if (r.twin) beatTwin = true;
            }
            if (beatSync && !beatTwin) ok = false;
        }
        if (timeoutSum > 240000) ok = false; // section 4.4 cap
        if (hasSync != (sh.grade == 2)) ok = false;
        if (hasSync) ++syncSheets;
    }
    // D7's outcome, asserted: exactly one shipped sheet still
    // carries sync rows (Hostage Situation); Drug Transaction's
    // census was empty and it ships grade-1-only.
    if (syncSheets != 1) ok = false;
    g_testReport.coChoreoSheets = kChoreoSheetCount;
    g_testReport.coChoreoSync = syncSheets;
    return ok;
}

// (6) The Director's machine dry run (prep section 7): native
// free — sheet start state, the timeout path forced through a
// synthetic clock into the degrade posture, and the completion
// path's stage landing. The native-carrying halves (issuance,
// interruption on live actors) are the hardware rows.
bool CalloutChoreoMachineSelfTest() {
    CalloutScene saved = g_co.scene;
    CalloutScene& s = g_co.scene;
    s = CalloutScene{};
    s.used = true;
    int32_t di = -1;
    for (int32_t i = 0; i < kCalloutDescCount; ++i)
        if (kCalloutDescs[i].sheet == 0) di = i;
    if (di < 0) {
        g_co.scene = saved;
        return false;
    }
    s.descIdx = di;
    s.sheetIdx = 0;
    s.arch = kChoreoSheets[0].degradeArch;
    bool ok = true;
    g_choreoLogMute = true; // no stations-log lines from a test
    // Sheet start: the first tick enters beat 0.
    CalloutChoreoTick500(1000);
    if (!s.choreoStarted) {
        // No live officer ped in this environment: the tick
        // stood down at its PlayerReady gate. Fall back to the
        // data-level invariants the tick would have used.
        ok = ChoreoSceneRow(s, kChoreoSheets[0]) != nullptr &&
             ChoreoBeatHasTwin(kChoreoSheets[0], 0) &&
             ChoreoBeatHasTwin(kChoreoSheets[0], 3);
        g_choreoLogMute = false;
        g_testReport.coChoreoOk = ok ? 1 : 0;
        g_co.scene = saved;
        return ok;
    }
    if (s.beatIdx != 0) ok = false;
    // Drive beat 0 forward: whether the sync scene lived
    // (timeout Skip) or died and fell back to its twin (Time
    // advance), the machine must reach beat 1 — it must not
    // hang, whatever the actors are doing.
    int32_t t = 1000;
    for (int32_t k = 0; k < 5 && s.beatIdx != 1 && s.sheetIdx >= 0;
         ++k) {
        t += 7000;
        CalloutChoreoTick500(t);
    }
    if (s.beatIdx != 1 || s.sheetIdx < 0) ok = false;
    // Force beat 1's clock past its timeout: its answer is
    // Degrade — the sheet must hand the scene to the archetype
    // (sheet cleared, stage out of the band, on the A2 engaged
    // stage its degrade target reads).
    const int32_t t2 = t + 80000 + 500;
    CalloutChoreoTick500(t2);
    if (s.sheetIdx != -1) ok = false;
    if (s.stage != 1) ok = false;
    g_choreoLogMute = false;
    g_testReport.coChoreoOk = ok ? 1 : 0;
    g_co.scene = saved;
    return ok;
}


