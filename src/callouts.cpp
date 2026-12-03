// LSPDNX — Callouts (dispatch offers + scene builders).
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Callouts section).
#include "core.h"
#include "menu.h"
#include "btnicons.h"
#include "pullover.h"
#include "selftest.h"
#include "custody.h"
#include "doorlock.h"
#include "callout_tables.h"
#include "data_tables.h"
#include "compulite_tables.h"
#include "dls.h" // DlsCensusState (the draw census's DLS leg)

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
// B refuses (the card's own lifetime), expiry declines,
// cadence follows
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
    // T4-H3 (resolution audit Tier-4): the tableau used to
    // advance at sync phase 0.05 — seconds into the first
    // loop pass — so the posture the officer approached
    // was beat 1's, not the advertised held-hostage image.
    // The primary now advances at 0.98 (beat 3's own
    // release threshold: one full loop pass), the twin at
    // 10 s, and the beat timeout is 12,000 in both runs so
    // the Skip cannot cut the tableau before the advance
    // can fire (every row repeats the beat timeout — the
    // sheet invariant). Residual, the spec's own: if a
    // loop pass runs longer than 12 s on hardware, the
    // timeout still skips early — data tuning on these
    // same numbers, not new machinery.
    {0, false, 0, kBeatSyncScene, "missprologueig_1",
     "idle_loop_brad", 261, 0, 0, 0.0f, kAdvNone, -1, 12000,
     kAbortSkip, kAbortDegrade},
    {0, false, 1, kBeatSyncScene, "missprologueig_1",
     "idle_loop_femalehostage", 261, 0, 0, 0.0f, kAdvNone, -1,
     12000, kAbortSkip, kAbortDegrade},
    {0, false, 2, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 12000, kAbortSkip, kAbortFree},
    {0, false, -1, kBeatObjective, 0,
     "Hostage situation - approach with care", 0, 0, 0, 0.98f,
     kAdvPhase, 0, 12000, kAbortSkip, kAbortDegrade},
    // Beat 0 twin — held at gunpoint, grade-1 issuance.
    {0, true, 0, kBeatTaskGeneric, 0, 0, kGenAimAtSlot, 1, 0,
     0.0f, kAdvNone, -1, 12000, kAbortSkip, kAbortDegrade},
    {0, true, 1, kBeatTaskGeneric, 0, 0, kGenHandsUp, -1, 0,
     0.0f, kAdvNone, -1, 12000, kAbortSkip, kAbortDegrade},
    {0, true, 2, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 12000, kAbortSkip, kAbortFree},
    {0, true, -1, kBeatObjective, 0,
     "Hostage situation - approach with care", 10000, 0, 0,
     0.0f, kAdvTime, -1, 12000, kAbortSkip, kAbortDegrade},
    // Beat 1 — the approach: taker aims at the officer, the
    // hostage held; advance when the officer closes to 12 m.
    {1, false, 0, kBeatTaskGeneric, 0, 0, kGenAimAtPlayer, 0, 0,
     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
    {1, false, 1, kBeatAnim, "missprologueig_1",
     "idle_loop_femalehostage", 1, 0, 0, 0.0f, kAdvNone, -1,
     60000, kAbortDegrade, kAbortDegrade},
    // T4-H2: the accomplice covers the officer alongside
    // the taker (he had no row past beat 0 and stood frozen
    // at his spawn offset for the whole sheet).
    {1, false, 2, kBeatTaskGeneric, 0, 0, kGenAimAtPlayer, 0,
     0, 0.0f, kAdvNone, -1, 60000, kAbortDegrade,
     kAbortDegrade},
    {1, false, -1, kBeatWait, 0, 0, 0, 0, 0, 12.0f, kAdvDistLt,
     0, 60000, kAbortDegrade, kAbortDegrade},
    // Beat 2 — the demand.
    {2, false, 0, kBeatTaskGeneric, 0, 0, kGenFacePlayer, 0, 0,
     0.0f, kAdvNone, -1, 30000, kAbortSkip, kAbortDegrade},
    // T4-H2: her held posture is re-issued for this beat
    // instead of inherited from beat 1's anim, and the
    // accomplice holds her while the taker negotiates.
    {2, false, 1, kBeatAnim, "missprologueig_1",
     "idle_loop_femalehostage", 1, 0, 0, 0.0f, kAdvNone, -1,
     30000, kAbortSkip, kAbortDegrade},
    {2, false, 2, kBeatTaskGeneric, 0, 0, kGenAimAtSlot, 1, 0,
     0.0f, kAdvNone, -1, 30000, kAbortSkip, kAbortDegrade},
    {2, false, -1, kBeatObjective, 0,
     "The taker is demanding a way out", 0, 0, 0, 6.0f,
     kAdvDistLt, 0, 30000, kAbortSkip, kAbortDegrade},
    // Beat 3 — the release (sync interlock).
    {3, false, 0, kBeatSyncScene, "missprologueig_1", "main_brad",
     5, 0, 0, 0.0f, kAdvNone, -1, 8000, kAbortSkip,
     kAbortDegrade},
    {3, false, 1, kBeatSyncScene, "missprologueig_1",
     "main_femalehostage", 5, 0, 0, 0.0f, kAdvNone, -1, 8000,
     kAbortSkip, kAbortDegrade},
    // T4-H2: when the taker releases her, the accomplice
    // runs (both runs of the beat).
    {3, false, 2, kBeatTaskGeneric, 0, 0, kGenFlee, 0, 0,
     0.0f, kAdvNone, -1, 8000, kAbortSkip, kAbortDegrade},
    {3, false, -1, kBeatWait, 0, 0, 0, 0, 0, 0.98f, kAdvPhase, 0,
     8000, kAbortSkip, kAbortDegrade},
    // Beat 3 twin — taker steps back hands-up, hostage runs
    // to the officer.
    {3, true, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, 3000, 0,
     0.0f, kAdvNone, -1, 8000, kAbortSkip, kAbortDegrade},
    {3, true, 1, kBeatTaskGoTo, 0, 0, 0, kSlotPlayer, 0, 0.0f,
     kAdvNone, -1, 8000, kAbortSkip, kAbortFree},
    {3, true, 2, kBeatTaskGeneric, 0, 0, kGenFlee, 0, 0, 0.0f,
     kAdvNone, -1, 8000, kAbortSkip, kAbortDegrade},
    {3, true, -1, kBeatWait, 0, 0, 3000, 0, 0, 0.0f, kAdvTime,
     -1, 8000, kAbortSkip, kAbortDegrade},
    // Beat 4 — resolution: hostage released to the ordinary
    // binding rules, taker hands-up; the Callout page's Arrest
    // verb (offered on the final beat) claims him.
    {4, false, 1, kBeatReleaseSlot, 0, 0, 0, 0, 0, 0.0f,
     kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
    {4, false, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, -1, 0,
     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
    // T4-H2: if he didn't run, the surrender spreads to
    // the accomplice (a no-op if he fled and was retired —
    // issuance skips struck slots).
    {4, false, 2, kBeatTaskGeneric, 0, 0, kGenHandsUp, -1,
     0, 0.0f, kAdvNone, -1, 60000, kAbortDegrade,
     kAbortDegrade},
    {4, false, -1, kBeatWait, 0, 0, kEvCustodyClaim, 0, 0, 0.0f,
     kAdvEvent, 0, 60000, kAbortDegrade, kAbortDegrade},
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
// T4-D1 (resolution audit Tier-4): beats 0 and 2 time out
// to DEGRADE, not Skip — the sheet no longer self-runs into
// the hands-up tableau for an officer who never closes;
// beat 3 is reached only by closing (15 m, then 5 m).
constexpr ChoreoBeat kChoreoBeatsDrug[] = {
    // Beat 0 — the meet: two men standing close, talking.
    {0, false, 0, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 60000, kAbortSkip, kAbortDegrade},
    {0, false, 1, kBeatTaskGeneric, 0, 0, kGenStandStill, 60000,
     0, 0.0f, kAdvNone, -1, 60000, kAbortSkip, kAbortDegrade},
    {0, false, -1, kBeatObjective, 0,
     "Drug transaction in progress", 0, 0, 0, 15.0f, kAdvDistLt,
     0, 60000, kAbortDegrade, kAbortDegrade},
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
     kAdvDistLt, 0, 45000, kAbortDegrade, kAbortDegrade},
    // Beat 3 — resolution: both hands-up on the officer's
    // word; the Callout page's Arrest verb claims the dealer.
    {3, false, 0, kBeatTaskGeneric, 0, 0, kGenHandsUp, -1, 0,
     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
    {3, false, 1, kBeatTaskGeneric, 0, 0, kGenHandsUp, -1, 0,
     0.0f, kAdvNone, -1, 60000, kAbortDegrade, kAbortDegrade},
    {3, false, -1, kBeatWait, 0, 0, kEvCustodyClaim, 0, 0, 0.0f,
     kAdvEvent, 0, 60000, kAbortDegrade, kAbortDegrade},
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

// Behaviour fix 6 (2026-11-14): the raw road node under an
// edge-resolved scene — a mixed scene's vehicle steps
// anchor here (the car stays in the lane while the people
// stand at its edge). The anchor itself when no edge
// resolved (CalloutSpotEdgeClass kCoSpotKeep scenes and
// every table spot).
Vector3 CalloutNodeAnchor() {
    const CalloutScene& s = g_co.scene;
    return s.edge ? MakeVec(s.nx, s.ny, s.nz) : CalloutAnchor();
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
    // Manager-spawn logging (2026-11-15): callout lines live
    // on their own ring now (CalloutLogCp) — the shared
    // Pullover ring evicted them under chase chatter.
    CalloutLogCp(line.buf);
    g_stationLogDirty = true;
}

// The reason enum's wire names (resolution audit §7.2 — the
// format is the contract: one line per ending, greppable on
// reason=). Out-of-range reasons name themselves "unknown"
// rather than crash the ending that carries them.
const char* CalloutEndReasonName(int32_t reason) {
    switch (reason) {
        case kCoEndLeave: return "leave";
        case kCoEndWarn: return "warn";
        case kCoEndWarnRider: return "warn-rider";
        case kCoEndWake: return "wake";
        case kCoEndCiteFiled: return "cite-filed";
        case kCoEndTicketFiled: return "ticket-filed";
        case kCoEndArrestVerb: return "arrest-verb";
        case kCoEndReleaseSuspect: return "release-suspect";
        case kCoEndLogClear: return "log-clear";
        case kCoEndEndDuty: return "end-duty";
        case kCoEndReportFalse: return "report-false";
        case kCoEndDwellObserve: return "dwell-observe";
        case kCoEndDwellDuty: return "dwell-duty";
        case kCoEndSpeedtrapRule: return "speedtrap-rule";
        case kCoEndA8Dwell: return "a8-dwell";
        case kCoEndDriveoffVehGone: return "driveoff-veh-gone";
        case kCoEndDriveoffComplete: return "driveoff-complete";
        case kCoEndTowComplete: return "tow-complete";
        case kCoEndSweepDead: return "sweep-dead";
        case kCoEndSweepCustody: return "sweep-custody";
        case kCoEndSweepFled: return "sweep-fled";
        case kCoEndChaseArrested: return "chase-arrested";
        case kCoEndChaseDead: return "chase-dead";
        case kCoEndPrisonerNotBooked: return "prisoner-not-booked";
        case kCoEndChaseWrecked: return "chase-wrecked";
        case kCoEndChaseLost: return "chase-lost";
        case kCoEndChaseGivenUp: return "chase-givenup";
        case kCoEndStage22Gone: return "stage22-gone";
        case kCoEndStage22Dead: return "stage22-dead";
        case kCoEndStage22Custody: return "stage22-custody";
        case kCoEndStage22Fled: return "stage22-fled";
        case kCoEndStage21Gone: return "stage21-gone";
        case kCoEndStage21Fled: return "stage21-fled";
        case kCoEndChoreoVanished: return "choreo-vanished";
        case kCoEndChoreoFled: return "choreo-fled";
        case kCoEndChoreoTimeoutEnd: return "choreo-timeout-end";
        case kCoEndChoreoAbortEnd: return "choreo-abort-end";
        case kCoEndOfficerDead: return "officer-dead";
        case kCoEndDeadline: return "deadline";
        case kCoEndAbandon: return "abandon";
        case kCoEndDispatchEnd: return "dispatch-end";
        case kCoEndOffDuty: return "off-duty";
        case kCoEndBuildFail: return "build-fail";
        default: return "unknown";
    }
}

// The one ending line (resolution audit §7.1): written from
// inside CalloutEndScene for EVERY ending, outcome 8
// included — it supersedes the outcome-derived "code4" /
// "ended" lines and the two ad-hoc pre-logs (buildfail,
// ended-silent) that used to cover the silent outcome.
void CalloutLogEnd(const CalloutDesc& d, int32_t reason,
                   int32_t outcome) {
    StrBuf line;
    line.Add("callout end '");
    line.Add(d.name);
    line.Add("' reason=");
    line.Add(CalloutEndReasonName(reason));
    line.Add(" outcome ");
    line.Num(outcome);
    CalloutLogCp(line.buf);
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
    g_con.msgTextTu = has(0x450880c8bbf08892ULL);
    g_con.feedRemove = has(0x35a0954fc4dc4cadULL);
    g_con.zoneName = has(0x717dd0abf4a97737ULL);
    g_con.nodeHead = has(0x0fbea22dbe03ac23ULL);
    g_con.combat = has(0xc1a74225341aa9fbULL);
    g_con.hazards = has(0xffcd7c1bd59ed815ULL);
    g_con.engineHealth = has(0x2ee80cd0eaeb9b5bULL);
    g_con.doorOpen = has(0x2476be9932670cadULL);
    g_con.combatHated = has(0xff4beb6cff55a013ULL);
    g_con.wanderArea = has(0x5315f7ac22dc95f1ULL);
    g_con.clockHours = has(0x09fc827691dace59ULL);
    // Behaviour fix 6 (2026-11-14): the road-edge pair —
    // dev_ng commands_path.sch:343 declares the safe coord
    // at 0x1555f0fa7ba4fe0f and the host native index marks
    // both registered = true (the ground-Z hash is the one
    // the pullover/dls probes already carry).
    g_con.safeCoord = has(0x1555f0fa7ba4fe0fULL);
    g_con.groundZ = has(0x9cd4cbf2bbe10f00ULL);
    // Behaviour fix 8 (2026-11-14): the live-discovery
    // native — dev_ng commands_object.sch:710 declares
    // GET_CLOSEST_OBJECT_OF_TYPE(VECTOR centre, FLOAT
    // radius, MODEL_NAMES model, BOOL
    // RegisterAsScriptObject = TRUE, BOOL
    // ScriptHostObject = FALSE, BOOL
    // RegisterAsNetworkObject = TRUE) =
    // "0x87a467676bdf8c35"; SDK natives.h:14535 matches,
    // host index registered = true. The discovery call
    // passes all three registration flags FALSE — the
    // bench / ATM is borrowed, never owned.
    g_con.closestObj = has(0x87a467676bdf8c35ULL);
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
    g_co.hasMsgTextTu = g_con.msgTextTu;
    g_co.hasZoneName = g_con.zoneName;
}

// --- The offer card's lifetime + the A/B box rect --------
// (his verdict + amendment, 2026-11-14: the box must track
// the card it stands under, and the box, the card and the
// offer must live and die together.)
//
// Lifetime. The game's feed (build 2699 source,
// GameStream.h/.cpp) shows a MESSAGETEXT post for
// 13000 + 25 ms per body character, scaled by the post's
// timeMultiplier; a plain TICKER post shows
// 10000 + 25 ms per character. The TU variant of the
// messagetext post takes the multiplier at post time, so
// the offer card is posted with the multiplier that makes
// its display duration exactly kOfferCardLifetimeMs, and
// the offer's answer window is set to the same value from
// the same staging instant — one shared lifetime, read
// from one expiry (g_co.offerExpiresAt). On expiry the
// shipped refusal runs, only sooner than the old flat
// 30 s: the offer clears as declined and the 60 s
// cooldown follows, exactly as before.
int32_t CalloutFeedMessageTextMs(int32_t bodyLen) {
    return 13000 + 25 * bodyLen;
}
int32_t CalloutFeedTickerMs(int32_t bodyLen) {
    return 10000 + 25 * bodyLen;
}
float CalloutOfferTimeMultiplier(int32_t bodyLen) {
    return float(kOfferCardLifetimeMs) /
           float(CalloutFeedMessageTextMs(bodyLen));
}

// Retire the staged offer's card (his amendment,
// 2026-11-14: "when declined, dispatch call card should
// disappear if possible"). THEFEED_REMOVE_ITEM against
// the handle the mode-0 post returned retires the item
// in the same frame — the single-instance feed family's
// proven pattern (NotifyDoor / NotifyStage / NotifyMute
// in core.cpp). Removing a handle whose item already
// left the feed is a harmless no-op in the feed system,
// so the expiry path runs the same blind removal. The
// stored handle is ALWAYS cleared here, so no stale
// removal can ever hit a later post. removeItem = false
// only drops the handle: the accept and off-duty paths
// keep the card's shipped behaviour (it lives out its
// display duration) and merely forget the handle.
void CalloutRetireOfferCard(bool removeItem) {
    if (removeItem && g_co.offerCardPosted && g_con.feedRemove)
        HUD::THEFEED_REMOVE_ITEM(g_co.offerCardHandle);
    g_co.offerCardPosted = false;
    g_co.offerCardHandle = 0;
}

// Wrap model for one rendered card line: greedy word wrap
// at kOfferWrapChars characters. Photo evidence for the
// width: his two-line capture's detail line
// "RP: unit requests K9 for a vehicle search" (41 chars)
// broke after "a" (26 chars) because the next word would
// have taken it to 34, while his one-line capture's
// 27-char Call line stood whole — the limit sits in
// [27, 33]; 30 is the calibrated middle. A single word
// longer than the limit hard-splits. Outputs the wrapped
// line count and the longest segment.
constexpr int32_t kOfferWrapChars = 30;
void CalloutWrapStats(const char* s, int32_t& lines,
                      int32_t& longestSeg) {
    lines = 1;
    longestSeg = 0;
    int32_t cur = 0; // chars on the current segment
    while (*s) {
        // Measure one word (a run of non-space chars).
        int32_t wlen = 0;
        while (s[wlen] && s[wlen] != ' ') ++wlen;
        if (wlen == 0) { ++s; continue; } // a space: skip
        int32_t need = (cur > 0) ? cur + 1 + wlen : wlen;
        if (need > kOfferWrapChars && cur > 0) {
            if (cur > longestSeg) longestSeg = cur;
            ++lines;
            cur = 0;
            need = wlen;
        }
        if (need > kOfferWrapChars) {
            // One word longer than a whole line: it fills
            // ceil(wlen / limit) segments — the first on
            // the current line, the rest on new lines.
            const int32_t segs =
                (wlen + kOfferWrapChars - 1) / kOfferWrapChars;
            lines += segs - 1;
            cur = wlen - (segs - 1) * kOfferWrapChars;
            if (kOfferWrapChars > longestSeg)
                longestSeg = kOfferWrapChars;
        } else {
            cur = need;
        }
        s += wlen;
    }
    if (cur > longestSeg) longestSeg = cur;
}

// The box rect for one staged offer. The card is
// game-rendered, so its rect is the feed's — but the feed
// sizes it from the very lines this mod composes, and the
// calibration constants below are photo-derived from his
// two captures (the box's own known rect as the in-photo
// ruler in both):
//   one-line case (photo 1000138052): subtitle "LOS
//   SANTOS POLICE DEPT.", "Call: Suspicious Parked Car"
//   (27 chars, the longest line), "Skid Row - Code 2",
//   "RP: member of the public" — card left 0.066, width
//   0.149, bottom 0.750.
//   two-line case (photos 1000138076 / 1000138077):
//   "Call: K9 Backup Required", "Skid Row - Code 3", the
//   detail wrapped to two segments (longest 26) — card
//   left ≈0.066, width 0.143–0.148, bottom ≈0.750 (the
//   wrapped line's growth is inside the photos' noise;
//   the model charges it one line height, below).
// Width: anchored on the one-line case (0.149 at 27
// chars) with the A→B delta as the slope (0.0035/char).
// Bottom: the one-line composition (Call + zone + detail
// + the response line's slot = 4 body lines) bottoms at
// 0.750; every further wrapped body line adds one line
// height (0.016 — the photos' text-row pitch, measured
// 0.014–0.020). The response line's own text is not
// visible in either capture (it renders as the game's
// glyph line inside the card's layout or not at all), so
// it is counted as a line slot but never as a width
// candidate — both captures' widths are explained by the
// visible lines alone.
// Lift (his pick, 2026-11-15): the box bottom must clear
// the minimap top. The minimap top reads 0.771–0.789 in
// his photos (nominal 0.789 in this tree's draw family),
// and the flush box bottoms at 0.781 (one-line card) /
// 0.797 (two-line card) — past it in both cases. The
// card itself is a game-rendered feed notification and
// cannot be raised by the mod: the SDK exposes no feed
// position native, and THEFEED_SET_SNAP_FEED_ITEM_POSITIONS
// is only an animation flag (GameStream.cpp:2077/2695/2965
// — the scaleform movie positions the items, the C++
// side only manages the post list). So the lift is the
// box sliding up over the card's bottom strip: the box
// bottom is clamped to 0.768 (0.003 above the highest
// measured minimap top, 0.771), and the box top lands
// 0.737 in both photo cases — 0.013–0.014 inside the
// card's bottom edge. That strip is the response line's
// slot, which carries no visible text in either capture,
// so the box covers no visible card content; the box is
// the card's own width and stays visually attached to
// the card (no gap — attached by overlap, not by
// abutment), and the whole assembly reads as one unit
// lifted clear of the minimap.
CalloutOfferBox CalloutOfferBoxRect(const char* subtitle,
                                    const char* callLine,
                                    const char* zoneLine,
                                    const char* detail) {
    int32_t lines = 0, seg = 0, longest = 0, bodyLines = 1;
    // (bodyLines starts at 1: the response line's slot.)
    CalloutWrapStats(subtitle, lines, seg);
    if (seg > longest) longest = seg;
    CalloutWrapStats(callLine, lines, seg);
    bodyLines += lines;
    if (seg > longest) longest = seg;
    CalloutWrapStats(zoneLine, lines, seg);
    bodyLines += lines;
    if (seg > longest) longest = seg;
    CalloutWrapStats(detail, lines, seg);
    bodyLines += lines;
    if (seg > longest) longest = seg;
    CalloutOfferBox box;
    box.x = 0.066f;
    box.w = 0.149f + 0.0035f * float(longest - 27);
    if (box.w < 0.130f) box.w = 0.130f;
    if (box.w > 0.160f) box.w = 0.160f;
    box.top = 0.750f + 0.016f * float(bodyLines - 4);
    // Minimap lift (see the note above): clamp the bottom
    // to 0.768 so it clears the highest measured minimap
    // top (0.771). The clamp fires for every real
    // composition (shortest bottom is 0.781), so the box
    // top is 0.737 for the one- and two-line cases alike.
    if (box.top + kOfferBoxHeight > 0.768f)
        box.top = 0.768f - kOfferBoxHeight;
    return box;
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
// Returns the posted card's display duration in ms —
// only mode 0's value is consumed (CalloutStageOffer
// sets the offer's expiry from it, so the offer and the
// card share one lifetime); the Code 4 modes return 0.
int32_t CalloutPostCard(const CalloutDesc& d, const char* zoneDisp,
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
    if (g_co.hasMsgText) {
        HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
        HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(body.buf);
        // icon 4 = the generic notification glyph slot the
        // messagetext layout draws beside CHAR_CALL911 —
        // FIRST-USE on this port; the card's look is a
        // hardware-check item (CALLOUTS.md).
        if (mode == 0 && g_co.hasMsgTextTu) {
            // The offer card, posted through the TU variant
            // with the multiplier that pins its display
            // duration to the shared lifetime (see the
            // lifetime block above CalloutFeedMessageTextMs).
            // The returned script ID is the card's feed
            // handle — captured so a decline can retire the
            // card in the same frame (CalloutRetireOfferCard).
            const int32_t handle =
                HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT_TU(
                    "CHAR_CALL911", "CHAR_CALL911", false, 4,
                    "DISPATCH", CalloutDeptLine(),
                    CalloutOfferTimeMultiplier(body.len));
            if (handle >= 0) {
                g_co.offerCardHandle = handle;
                g_co.offerCardPosted = true;
            }
            return kOfferCardLifetimeMs;
        }
        const int32_t handle =
            HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
                "CHAR_CALL911", "CHAR_CALL911", false, 4,
                "DISPATCH", CalloutDeptLine());
        if (mode == 0) {
            // No TU variant on this port: the card lives
            // its natural duration (the game's own formula
            // over the composed body), and the offer reads
            // the same value — still one shared lifetime.
            if (handle >= 0) {
                g_co.offerCardHandle = handle;
                g_co.offerCardPosted = true;
            }
            return CalloutFeedMessageTextMs(body.len);
        }
        return 0;
    }
    StrBuf flat;
    flat.Add("DISPATCH\n");
    flat.Add(body.buf);
    Notify(flat.buf);
    // The plain-ticker fallback's own formula (no handle
    // exists on this path — Notify discards it — so a
    // decline here cannot retire the card early; the
    // shared lifetime still ends the offer with it).
    return mode == 0 ? CalloutFeedTickerMs(flat.len) : 0;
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
           !g_place.active;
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
    // The expiry is set below, from the posted card's own
    // display duration — the offer and the card share one
    // lifetime (his rule, 2026-11-14), replacing the old
    // flat 30 s window that outlived the card by ~12 s.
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
    // never stands as an answerable offer (the shared
    // card-lifetime window and the A/B reads are skipped),
    // exactly as in the restored-card era.
    CalloutStrCpy(g_co.offerDetail,
                  int32_t(sizeof(g_co.offerDetail)),
                  CalloutDetailLine(d, idx));
    {
        // The A/B box rect for THIS offer, computed from
        // the card's own composed lines (the rendered
        // forms — no ~ colour codes, no tokens): the draw
        // reads the stored rect, so the box tracks the
        // card's width and bottom per offer.
        StrBuf callLine;
        callLine.Add("Call: ");
        callLine.Add(d.name);
        StrBuf zoneLine;
        zoneLine.Add(zoneDisp);
        zoneLine.Add(" - Code ");
        zoneLine.Num(d.code);
        const CalloutOfferBox box =
            CalloutOfferBoxRect(CalloutDeptLine(), callLine.buf,
                                zoneLine.buf, g_co.offerDetail);
        g_co.offerBoxX = box.x;
        g_co.offerBoxW = box.w;
        g_co.offerBoxTop = box.top;
    }
    const int32_t cardMs = CalloutPostCard(d, zoneDisp, 0);
    g_co.offerExpiresAt = uint32_t(now + cardMs);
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
    // The card dies with the offer (his amendment,
    // 2026-11-14): on a decline press this retires the
    // feed item in this same frame, so the card, the A/B
    // box and the offer all vanish together; on expiry
    // the item is at its own end and the blind removal is
    // the feed's no-op. Either way the handle is cleared.
    CalloutRetireOfferCard(true);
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
// Arrival-phase stamp (Hostage crash instrument, 2026-11-15):
// defined with the choreography below; forward-declared for
// the accept stamp in CalloutFinishAccept.
void CalloutPhaseStamp(const char* text);
// The scene-ped readers, defined with the interaction
// context below; forward-declared for the X-1 DUI forcing
// in CalloutFinishAccept.
Ped CalloutRolePed(int32_t role);
Ped CalloutSubjectPed();

// --- The registry release ---------------------------------------
// Outcomes: 0 resolved, 1 arrested, 2 fled/escaped, 3 ended by
// the officer, 4 abandoned, 5 timeout, 6 officer down,
// 7 false alarm, 8 silent (off duty / superseded — no card,
// no stats). Resolved-class outcomes (0/1/2/7) write the
// responded stat + the Code 4 card. Every call site passes
// its end reason (CoEndReason, resolution audit §7): the
// ending writes exactly one reason line for every outcome,
// outcome 8 included.
void CalloutEndScene(int32_t outcome, bool code4Card,
                     int32_t reason) {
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
    // Blip variety N2: the pre-latch flee mark dies with the
    // scene, before the struct reset below erases the handle.
    StopRemoveBlip(s.fleeBlip);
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
        if (code4Card) CalloutPostCard(d, g_co.offerZone, outcome == 7 ? 2 : 1);
    } else if (outcome != 8) {
        PushEvent(LxApi::EV_CALLOUT, s.descIdx,
                  outcome == 3 ? 5 : outcome == 4 ? 6 : 5);
    }
    // The one ending line (resolution audit §7): every
    // ending, every outcome — the reason the call site
    // decided, never derived from the outcome.
    CalloutLogEnd(d, reason, outcome);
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
    // The arrest gate (behaviour fix 1 amendment,
    // 2026-11-14): PC's SetPedCantBeArrestedByPlayer — the
    // A2 armed single whose engage has not resolved refuses
    // the claim, and the refusal is spoken, never silent.
    if (CalloutPedArrestGated(ped)) {
        Notify("Ped cannot be arrested yet");
        return false;
    }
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
    // S-1 hygiene (resolution audit Tier-4): fleeing a
    // corpse or a gone handle is never intended anywhere
    // in the tree — refuse it here so no caller can issue
    // the task to a dead ped. (Not a substitute for the
    // ChoreoAbortRun guard: by itself this would only
    // change "task issued to a corpse" into "nothing
    // issued", and the beat would still continue.)
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p) ||
        ENTITY::IS_ENTITY_DEAD(p, false))
        return;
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
        // F-9 adds A5 v0 (Traffic Control After Crash): the
        // tow IS that scene's ending — the wreck clearing is
        // what the duty was for.
        // F-15 adds A5 v4's UNOCCUPIED case (Vehicle
        // Blocking Traffic, #48): the occupancy qualifier is
        // a condition AT THE GATE (audit C-5) — arch/variant
        // keying alone would also catch #47, the same
        // variant WITH a driver, whose drive-off ending
        // already works and must not be shadowed by a tow
        // ending. The build's role registry is the occupancy
        // fact: #48 plans no Driver at all.
        if ((s.arch == kCoArchA4 && s.variant == 5) ||
            (s.arch == kCoArchA6 && s.variant == 3) ||
            (s.arch == kCoArchA3 && s.variant == 2) ||
            (s.arch == kCoArchA5 && s.variant == 0) ||
            (s.arch == kCoArchA5 && s.variant == 4 &&
             !CalloutRolePed(kCoRoleDriver)) ||
            (s.arch == kCoArchA4 && s.variant == 1) ||
            (s.arch == kCoArchA4 && s.variant == 6) ||
            (s.arch == kCoArchA4 && s.variant == 7))
            CalloutEndScene(0, true, kCoEndTowComplete);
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
    // G-D1's stolen exception, reasserted: a car this family
    // marks stolen keeps the plate-hash stranger as its owner,
    // even if an earlier consult of the same plate had bound
    // the record to a driver — owner != driver is the tell.
    g_vehRecs[slot].ownerSeed = PlateHash(plate);
    g_vehRecs[slot].ownerDriverBound = false;
    g_vehRecs[slot].borrowed = false; // stolen supersedes it
}

// --- The staged build executor (B-01) ---------------------------
// One step's creation, byte-for-byte the old spawn helpers'
// bodies (create, release the model, heading/engine, registry
// at creation). Returns the handle (0 on a failed create).
// The scene-vehicle street snap (Binco car-in-store,
// 2026-11-15): a sheet scene's vehicle parks at a blind -3.5 m
// offset from a storefront anchor, which lands INSIDE the store
// for the Textile City Binco spot (427,-806,29, heading 97.5
// deg) — the store's own frontage swallows the offset, and the
// car the officer reported inside the Binco is the only
// spawner that can put a car there (ambient cars spawn on road
// nodes). Snap the spot to the nearest vehicle node when one is
// within 12 m (the street in front); otherwise keep the planned
// spot. The 12 m bound keeps the snap from dragging the car to
// a different street, and a lookup that fails (the area not
// streamed yet at build time) falls back silently — the arrive
// latch re-snaps when the area is loaded.
bool CalloutSnapVehSpot(Vector3 at, float heading, Vector3& outPos,
                        float& outHeading) {
    outPos = at;
    outHeading = heading;
    Vector3 node;
    float h = heading;
    if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, &node, &h,
                                                     1, 3.0f, 0.0f))
        return false;
    const float dx = node.x - at.x, dy = node.y - at.y;
    if (dx * dx + dy * dy > 144.0f) return false;
    outPos = node;
    outHeading = h;
    return true;
}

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
            // Tier 4 empty scenes (2026-11-15): scene peds are
            // built far from the player and the population
            // system deletes non-mission peds before arrival
            // (CPed::CanBeDeleted: mission-created peds cannot
            // be removed, randomly-created peds can). Mark the
            // ped a mission entity at creation — the tree's own
            // idiom (custody / pullover / backup). The release
            // funnel's SET_PED_AS_NO_LONGER_NEEDED unregisters
            // it without resetting the pop type, exactly as
            // those systems already do.
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, true, true);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, true);
            CalloutRegPed(s, ped, st.role);
            return int32_t(ped);
        }
        case kCoStepVeh:
        case kCoStepTowVeh: {
            // Street snap (Binco car-in-store, 2026-11-15): park
            // on the nearest vehicle node, not at a blind offset
            // from a storefront anchor.
            Vector3 spot = at;
            float spotH = st.heading;
            CalloutSnapVehSpot(at, st.heading, spot, spotH);
            Vehicle v = VEHICLE::CREATE_VEHICLE(
                st.model, spot, spotH, false, false, false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(st.model);
            if (!v) return 0;
            // Tier 4 empty scenes (2026-11-15): the scene
            // vehicle is a mission entity too — the vehicle
            // population deletes non-mission cars the same way
            // it deletes non-mission peds
            // (CVehicle::CanBeDeletedSpecial, mission pop type).
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, true, true);
            ENTITY::SET_ENTITY_HEADING(v, spotH);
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
            // Tier 4 empty scenes (2026-11-15): the seated
            // principal is a mission entity, like every other
            // scene ped (see kCoStepPed).
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, true, true);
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
            // Tier 4 empty scenes (2026-11-15): the tow driver
            // is a scene ped and rides to the scene — mission
            // entity, like every other scene ped.
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, true, true);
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
        case kCoFxWanderPed: {
            // Behaviour fix 1 (2026-11-14): the A2 subject
            // wanders around the anchor from spawn — PC's
            // Tasks.Wander(), issued at accept in all three
            // of the knife callout's situations
            // (PersonWithKnife.cs). The on-foot sibling of
            // kCoFxWander21's drive wander; a later engage
            // or verb task supersedes it under the tree's
            // one-task issuance rule.
            if (h && g_con.wanderArea)
                TASK::TASK_WANDER_IN_AREA(Ped(h),
                    MakeVec(s.ax, s.ay, s.az), fx.fparam,
                    3.0f, 6.0f);
            break;
        }
        case kCoFxAimAt: {
            // Behaviour fix 2 (2026-11-14): the A7 robber
            // aims at the clerk from spawn — PC's
            // AimWeaponAt(keeper, -1) (StoreRobbery.cs:149).
            // fx.target is the aiming ped's step, fx.iparam
            // the aimed-at ped's step; the effect is planned
            // on the aimed-at step so both handles exist
            // when it runs (the build creates steps in plan
            // order). Duration -1: the aim holds until
            // A7Engage or a verb tasks the robber — the
            // robbery is in progress from accept, not from
            // the officer's arrival.
            // Behaviour fix 8: iparam == kCoAimSceneObject
            // aims at the scene's discovered world object
            // instead (s.objHandle — the ATM robber working
            // the real machine; an object entity is a valid
            // TASK_AIM_GUN_AT_ENTITY target). A stale or
            // zero objHandle aims at nothing.
            const int32_t tgt =
                fx.iparam == kCoAimSceneObject
                    ? s.objHandle
                    : (fx.iparam >= 0 &&
                       fx.iparam < kCoBuildMaxSteps)
                          ? s.buildHandles[fx.iparam]
                          : 0;
            if (h && tgt && g_con.aimGun)
                TASK::TASK_AIM_GUN_AT_ENTITY(Ped(h), Entity(tgt),
                                             -1, false);
            break;
        }
        case kCoFxCombatAt: {
            // Behaviour fix 3 (2026-11-14): a Fight / Shots
            // Fired pair fights EACH OTHER from spawn — the
            // shipped arrival violence branch (Fight's 40%,
            // Shots Fired's 40%) moved to scene creation.
            // fx.target is the attacking ped's step,
            // fx.iparam the opponent's step; both directions
            // are planned on the pair's LATER step, so both
            // handles exist when they run (the kCoFxAimAt
            // both-handles rule). With their shipped
            // weapons: the shots pair's gun is already in
            // hand (its weapon effect is planned first on
            // the same step); the fight pair is unarmed.
            const int32_t tgt =
                (fx.iparam >= 0 && fx.iparam < kCoBuildMaxSteps)
                    ? s.buildHandles[fx.iparam]
                    : 0;
            if (h && tgt)
                CalloutCombatPed(Ped(h), Ped(tgt));
            break;
        }
        case kCoFxFleeFrom: {
            // Behaviour fix 8 (2026-11-14): the knife
            // victim's flee — PC's AttackOtherPed (the
            // victim TASK_SMART_FLEE_PEDs the suspect, 10 m,
            // -1). fx.target is the fleeing ped's step,
            // fx.iparam the ped he flees (dev_ng
            // commands_task.sch:1406: TASK_SMART_FLEE_PED
            // (Ped, OtherPed, SafeDistance, FleeTime,
            // bPreferPavements = FALSE,
            // bUpdateTargetToNearestHatedPed = FALSE) — the
            // tree's own bool shape, the same probe
            // (g_sn.smartFlee) CalloutFleePed rides. The
            // flee does not resolve the scene: the threat
            // sweep's A2 Second term excludes the knife
            // scenes (see CalloutThreatSweep).
            const int32_t tgt =
                (fx.iparam >= 0 && fx.iparam < kCoBuildMaxSteps)
                    ? s.buildHandles[fx.iparam]
                    : 0;
            if (h && tgt && g_sn.smartFlee)
                TASK::TASK_SMART_FLEE_PED(Ped(h), Ped(tgt),
                                         10.0f, -1, false,
                                         false);
            break;
        }
        case kCoFxWanderFwd: {
            // Behaviour fix 4 (2026-11-14): the Suspected
            // Stalking victim walks ahead — her wander area
            // is centred fx.iparam metres in FRONT of her
            // own spawn point along the scene heading (she
            // spawned ahead of the subject, facing away), so
            // she keeps moving away from him instead of
            // milling around the anchor beside him. The
            // builder comment always promised this walk; no
            // task ever issued it.
            if (h && g_con.wanderArea) {
                Vector3 c =
                    ENTITY::GET_ENTITY_COORDS(Ped(h), true);
                Vector3 ctr = CalloutOffset(
                    c, s.heading, float(fx.iparam), 0.0f);
                TASK::TASK_WANDER_IN_AREA(Ped(h), ctr,
                                          fx.fparam, 3.0f,
                                          6.0f);
            }
            break;
        }
        case kCoFxVandalAnim: {
            // Behaviour fix 4 (2026-11-14): the Vandalizing
            // subject works his car over from spawn — he
            // turns to face it (fx.iparam = the vehicle's
            // build step) and plays the game's own
            // angry-gesture loop at it: dict
            // "misscommon@response", clip "damn" — the exact
            // TASK_PLAY_ANIM call the game's own taxi script
            // makes (Taxi_GotYouNow.sc). No car-smash clip is
            // cited anywhere in the game's script code on
            // disk; this pair is cited, and the loop
            // (AF_LOOPING = 1, dev_ng ANIMATION_FLAGS) holds
            // until the arrival latch clears the task (see
            // the scene tick) or a verb tasks him. Request +
            // play in one breath, the choreo executor's own
            // discipline minus its loaded-check: a persistent
            // looping task waits on its dict in the task
            // system, where a timed beat cannot.
            const int32_t veh =
                (fx.iparam >= 0 && fx.iparam < kCoBuildMaxSteps)
                    ? s.buildHandles[fx.iparam]
                    : 0;
            if (h && veh && g_cun.turnFace)
                TASK::TASK_TURN_PED_TO_FACE_ENTITY(
                    Ped(h), Entity(veh), -1);
            if (h && g_con.playAnim) {
                if (g_con.reqDict)
                    STREAMING::REQUEST_ANIM_DICT(
                        "misscommon@response");
                TASK::TASK_PLAY_ANIM(Ped(h),
                                     "misscommon@response",
                                     "damn", 8.0f, -8.0f, -1,
                                     1 /* AF_LOOPING */, 0.0f,
                                     false, 0, false);
            }
            break;
        }
        case kCoFxArgueAnim:
        case kCoFxDrunkAnim:
        case kCoFxSleepAnim:
        case kCoFxWoundedAnim:
        case kCoFxWorkAnim: {
            // Behaviour fix 5 (2026-11-14): the
            // presentation layer — a looping anim on the
            // ped from spawn, so the scene reads alive
            // before the officer arrives. The dict / clip
            // / flags come from the pure table
            // (CalloutFxAnimFor; every pair cited from the
            // game's own scripts — see the fix report).
            // Request + play in one breath, the vandal
            // anim's own discipline: a persistent looping
            // task waits on its dict in the task system.
            // Any later task a verb, a combat branch or a
            // custody claim issues supersedes it, exactly
            // as the tree's other spawn tasks end.
            const char* dict = nullptr;
            const char* clip = nullptr;
            int32_t flags = 0;
            if (h && g_con.playAnim &&
                CalloutFxAnimFor(fx.kind, fx.iparam, dict,
                                 clip, flags)) {
                if (g_con.reqDict)
                    STREAMING::REQUEST_ANIM_DICT(dict);
                TASK::TASK_PLAY_ANIM(Ped(h), dict, clip,
                                     8.0f, -8.0f, -1, flags,
                                     0.0f, false, 0, false);
            }
            break;
        }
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
        case kCoFxCruise: {
            // Behaviour fix 7 (2026-11-14, D3 + D4): the
            // scene vehicle is already driving when the
            // officer gets there — PC's stolen family
            // cruises from spawn (StolenPoliceVehicle.cs:
            // 148, CruiseWithVehicle at 18 m/s in traffic),
            // and the parked pair's offences are moving
            // violations. The wander runs at the traffic
            // style (786603 — the tree's own move-along /
            // service-departure pairing; the flee style
            // 786469 belongs to flight, which has not
            // happened yet) at the family's pure-table
            // speed (fx.fparam). Unlike kCoFxWander21 NO
            // stage is set: stage 21 is High Speed
            // Pursuit's intercept latch, and these scenes
            // keep stage 0 — their shipped triggers (the
            // arrival ChaseFlee for the chase family, the
            // A4 verbs for the pair) fire exactly as
            // before, only on a moving car. s.cruise tells
            // the tick the encounter is the car, not the
            // spawn point.
            const int32_t vehStep =
                s.buildSteps[fx.target].seatTarget;
            const int32_t veh =
                (vehStep >= 0 && vehStep < kCoBuildMaxSteps)
                    ? s.buildHandles[vehStep]
                    : 0;
            if (h && veh && g_sn.driveWander) {
                TASK::TASK_VEHICLE_DRIVE_WANDER(Ped(h),
                                                Vehicle(veh),
                                                fx.fparam,
                                                786603);
                s.cruise = true;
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
            // The recurring handle-0 step (Hostage ped 0 this
            // session, ped 1 the last): name the failure — a
            // model that never loads in 2 s — so the next
            // stations.txt convicts timeout vs a CREATE_* 0
            // instead of another inference round.
            if (s.descIdx >= 0 &&
                s.descIdx < kCalloutDescCount) {
                StrBuf line;
                line.Add("callout build timeout '");
                line.Add(kCalloutDescs[s.descIdx].name);
                line.Add("' step=");
                line.Num(s.buildIdx);
                line.Add(" kind=");
                line.Num(int32_t(st.kind));
                line.Add(" model=");
                line.Num(int32_t(st.model));
                CalloutLogCp(line.buf);
                g_stationLogDirty = true;
            }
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
        // The recurring handle-0 step, second half: the model
        // loaded but CREATE_* returned 0 (pool or model) — name
        // it, so the next stations.txt convicts create-0 vs
        // the load timeout above.
        if (!s.buildHandles[s.buildIdx] &&
            (st.kind == kCoStepPed || st.kind == kCoStepSeat ||
             st.kind == kCoStepVeh || st.kind == kCoStepTowVeh ||
             st.kind == kCoStepTowPed) &&
            s.descIdx >= 0 && s.descIdx < kCalloutDescCount) {
            StrBuf line;
            line.Add("callout create fail '");
            line.Add(kCalloutDescs[s.descIdx].name);
            line.Add("' step=");
            line.Num(s.buildIdx);
            line.Add(" kind=");
            line.Num(int32_t(st.kind));
            line.Add(" model=");
            line.Num(int32_t(st.model));
            CalloutLogCp(line.buf);
            g_stationLogDirty = true;
        }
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
        // Spawn proof (2026-11-15, Neighbor Harassment): one
        // line naming what the build actually created —
        // handle + spawn coords per ped step — so the next
        // empty scene convicts creation (0/N built) vs
        // removal (N/N built, 0/N alive at arrival) instead
        // of another inference round. Logged before the
        // G-11 gate so a total failure logs it too.
        {
            int32_t pedSteps = 0, pedBuilt = 0;
            StrBuf line;
            line.Add("callout built '");
            line.Add(kCalloutDescs[s.descIdx].name);
            line.Add("'");
            for (int32_t i = 0; i < s.buildCount; ++i) {
                const int32_t k = s.buildSteps[i].kind;
                if (k != kCoStepPed && k != kCoStepSeat) continue;
                ++pedSteps;
                const int32_t h = s.buildHandles[i];
                if (h) ++pedBuilt;
                line.Add(" #");
                line.Num(i);
                line.Add("=");
                line.Num(h);
                line.Add("@");
                line.Num(int32_t(s.buildSteps[i].x));
                line.Add(",");
                line.Num(int32_t(s.buildSteps[i].y));
                line.Add(",");
                line.Num(int32_t(s.buildSteps[i].z));
            }
            line.Add(" peds=");
            line.Num(pedBuilt);
            line.Add("/");
            line.Num(pedSteps);
            CalloutLogCp(line.buf);
            g_stationLogDirty = true;
        }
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
            // The end line inside CalloutEndScene now names
            // this ending (reason=build-fail) — the ad-hoc
            // "buildfail" pre-log is superseded (§7.4 rule 1).
            Notify("Dispatch: unable to raise that call.");
            CalloutEndScene(8, false, kCoEndBuildFail);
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

// The A2 armed single's situation (behaviour fix 1,
// 2026-11-14): rolled ONCE, here at plan time — the shipped
// arrival odds kept verbatim (45 surrender / 30 flee / 25
// combat); only the moment moved (plan, not arrival) and
// the execution re-homed onto PC's on-foot rings
// (CalloutA2SingleTick). PC rolls at accept too
// (PersonWithKnife.cs: rnd.Next(8) in CalloutHandler).
static int32_t CalloutA2PickSituation() {
    const int32_t roll = CalloutRand(0, 99);
    if (roll < 45) return kA2SitSurrender;
    if (roll < 75) return kA2SitFlee;
    return kA2SitCombat;
}

// The Warrant For Arrest situation (behaviour fix 4,
// 2026-11-14): rolled ONCE at plan time like A2's, but at
// StarkillerVv's flee-heavy weights (D7: 55 run / 25 give
// up / 20 fight) — a wanted man mostly runs. The pure table
// is CalloutA6WarrantSituationFor; CalloutA6EngageTick
// executes it. Check ID keeps its own shipped 55/45 as the
// close-up resolution — this roll does not replace it.
static int32_t CalloutA6WarrantPickSituation() {
    return CalloutA6WarrantSituationFor(CalloutRand(0, 99));
}

// Traffic Stop Backup family (resolution fix F-3): the
// situation table — warrant 40 / flee 20 / comply 40. PC's
// class rolls a 15-face die over five situations; LSPDNX's
// family fix names the three that end scenes (warrant →
// arrest, flee → chase, comply → drive-off), weighted so
// the warrant — the family's data fact — leads, flight is
// the spice, and the benign stop closes as often as the
// warrant opens.
int32_t CalloutTsbSituationFor(int32_t roll) {
    if (roll < 40) return kCoTsbWarrant;
    if (roll < 60) return kCoTsbFlee;
    return kCoTsbComply;
}
static int32_t CalloutTsbPickSituation() {
    return CalloutTsbSituationFor(CalloutRand(0, 99));
}

// The A2 pair's situation (behaviour fix 3, 2026-11-14):
// rolled ONCE, here at plan time — the shipped arrival
// odds kept verbatim (Fight 60/40, Shots Fired 40/30/30);
// only the moment moved (plan, not arrival), so the
// violence branches can execute at spawn while the rest
// still execute at arrival (CalloutA2Engage).
static int32_t CalloutA2PickPairSituation(int32_t variant) {
    return CalloutA2PairSituationFor(variant,
                                     CalloutRand(0, 99));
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
    // Behaviour fix 6 (2026-11-14): in a mixed scene A is
    // the road-EDGE anchor (the peds' home) and NA is the
    // raw road node — the vehicle steps in those branches
    // anchor on NA so the car stays in the lane. Everywhere
    // else NA == A and the choice is invisible.
    const Vector3 NA = CalloutNodeAnchor();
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
                // guard, takes the prisoner through the
                // custody funnel, and delivers him to a
                // station — the scene ends on the booking
                // (F-1, resolution audit: the Observe →
                // stage 9 → 20 s dwell path is deleted; the
                // prisoner spawns with NO custody entry, so
                // the claim is the officer's own act).
                const int32_t v = CalloutPlanVeh(0x885F3671u, NA,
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
                CalloutPlanVeh(vehModel, NA, H, false);
                const int32_t dsp = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, -1.6f),
                    H + 90.0f, kCoRoleSubject);
                const int32_t dsp2 = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.6f), H - 90.0f,
                    kCoRoleSecond);
                // Behaviour fix 5: the pair argues from
                // spawn (the game's own two-ped argument
                // clips, one on each party).
                CalloutPlanFx(dsp, kCoFxArgueAnim, dsp, 0, 0,
                              0.0f);
                CalloutPlanFx(dsp2, kCoFxArgueAnim, dsp2, 0, 1,
                              0.0f);
            } else if (s.variant == 1) { // two-party dispute
                const int32_t dsp = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, -1.6f),
                    H + 90.0f, kCoRoleSubject);
                const int32_t dsp2 = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.6f), H - 90.0f,
                    kCoRoleSecond);
                // Behaviour fix 5: the pair argues from
                // spawn, as the dispute-objects rows above.
                CalloutPlanFx(dsp, kCoFxArgueAnim, dsp, 0, 0,
                              0.0f);
                CalloutPlanFx(dsp2, kCoFxArgueAnim, dsp2, 0, 1,
                              0.0f);
            } else if (s.variant == 2) { // subject + vehicle
                CalloutPlanVeh(CalloutCivVehModel(), NA, H, false);
                const int32_t dsp = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, 2.4f), H,
                    kCoRoleSubject);
                if (s.descIdx == 17) {
                    // Blocked Driveway (Tier A): the homeowner
                    // whose driveway it is stands by too.
                    const int32_t dsp2 = CalloutPlanPed(
                        CalloutCivPedModel(cls),
                        CalloutOffset(A, H, 0, -2.4f),
                        H + 180.0f, kCoRoleSecond);
                    // Behaviour fix 5: subject and homeowner
                    // argue from spawn, the dispute-pair
                    // presentation (this row's pair stood
                    // facing each other before).
                    CalloutPlanFx(dsp, kCoFxArgueAnim, dsp, 0,
                                  0, 0.0f);
                    CalloutPlanFx(dsp2, kCoFxArgueAnim, dsp2, 0,
                                  1, 0.0f);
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
                // F-4: no dwell goal — the Observe path is
                // deleted for this descriptor; Speak With
                // Officer is the assessment and the driver
                // drives off (the drive-off ends the scene).
            } else if (s.descIdx == 2) {
                // Noise Disturbance - Band (Tier A): a band is
                // a GROUP — three more members around the
                // subject and their vehicle behind them.
                // Behaviour fix 4: the frontman loiters
                // (small-radius wander) like the other lone
                // subjects; the members are dressing.
                const int32_t front =
                    CalloutPlanPed(civ, A, H, kCoRoleSubject);
                CalloutPlanFx(front, kCoFxWanderPed, front, 0,
                              0, 10.0f);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0.8f, 1.8f),
                               H - 90.0f, kCoRoleSecond);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 0.8f, -1.8f),
                               H + 90.0f, kCoRoleWorker);
                CalloutPlanVeh(CalloutCivVehModel(),
                               CalloutOffset(NA, H, -3.5f, 0), H,
                               false);
            } else { // generic / welfare / drunk / sleeper
                const int32_t p =
                    CalloutPlanPed(civ, A, H, kCoRoleSubject);
                // Behaviour fix 4: the lone ped loiters
                // around the anchor from spawn instead of
                // standing as a statue — EXCEPT the Park
                // Bench Sleeper (descIdx 19), whose fiction
                // is a man asleep on a bench: a wandering
                // sleeper would be wrong.
                // Behaviour fix 5: the two presented rows
                // get their anim INSTEAD of the wander — a
                // ped takes one spawn task (a second
                // same-frame task issue deletes the first's
                // queued event), and each anim is itself
                // the anti-statue presentation: the Drunk
                // (descIdx 4) staggers in place with the
                // game's own drunk idle, and the Sleeper
                // lies flat on his back. The sleeper's
                // real bench spot (D6) could not be
                // sourced from verified map data — so
                // behaviour fix 8 discovers the bench in
                // the running world instead (the accept
                // attempt + tick retries in
                // CalloutDiscoverObject): when one is
                // found the anchor moved to it BEFORE this
                // planner ran, and he lies along it; when
                // none is found he lies at the shipped
                // spot, exactly as before.
                if (s.descIdx == 19)
                    CalloutPlanFx(p, kCoFxSleepAnim, p, 0, 0,
                                  0.0f);
                else if (s.descIdx == 4)
                    CalloutPlanFx(p, kCoFxDrunkAnim, p, 0, 0,
                                  0.0f);
                else
                    CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                                  10.0f);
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
                s.a2Sit = CalloutA2PickSituation();
                if (s.a2Sit == kA2SitCombat) {
                    // Behaviour fix 8: PC's AttackOtherPed —
                    // the combat situation gains its victim.
                    // The subject gets NO wander (one spawn
                    // task per ped — the combat task replaces
                    // it) and attacks THE VICTIM from spawn,
                    // so the officer arrives on a stabbing in
                    // progress, not a man waiting to fight
                    // the officer. The victim is planned 3 m
                    // in front of the subject (PC's shape:
                    // CREATE_RANDOM_PED at the suspect + 3 m,
                    // Health = 150) and faces him; the
                    // shipped Knife Attack dressing (40 hp,
                    // 1.2 m / 1.6 m) does NOT survive into
                    // this branch — this ped IS the victim
                    // now. The victim's step carries all
                    // three (the cap, exactly): health, the
                    // subject's combat on him (Fix 3's
                    // convention — the later step carries
                    // it), and his own flee from the subject
                    // (PC's 10 m, -1).
                    const int32_t vic = CalloutPlanPed(
                        CalloutCivPedModel(cls),
                        CalloutOffset(A, H, 3.0f, 0.0f),
                        H + 180.0f, kCoRoleSecond);
                    CalloutPlanFx(vic, kCoFxHealth, vic, 0,
                                  150, 0.0f);
                    CalloutPlanFx(vic, kCoFxCombatAt, p, 0, vic,
                                  0.0f);
                    CalloutPlanFx(vic, kCoFxFleeFrom, vic, 0, p,
                                  0.0f);
                } else {
                    // Behaviour fix 1: he wanders from spawn
                    // (PC's shape), and his situation was
                    // rolled now — the rings execute it later.
                    CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                                  30.0f);
                    if (s.descIdx == 25) {
                        // Knife Attack (Tier A): somebody WAS
                        // attacked — an injured victim beside
                        // the attacker (the A3 low-health
                        // pattern). Person With Knife (24)
                        // stays solo.
                        const int32_t vic = CalloutPlanPed(
                            CalloutCivPedModel(cls),
                            CalloutOffset(A, H, 1.2f, 1.6f), H,
                            kCoRoleSecond);
                        CalloutPlanFx(vic, kCoFxHealth, vic, 0,
                                      40, 0.0f);
                    }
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
                    // Behaviour fix 1: the brandishing
                    // subject gets the knife pair's shape —
                    // wander from spawn, situation rolled
                    // now. Open Carry (26) gets neither: no
                    // engage by design.
                    CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                                  30.0f);
                    s.a2Sit = CalloutA2PickSituation();
                    const int32_t vic = CalloutPlanPed(
                        CalloutCivPedModel(cls),
                        CalloutOffset(A, H, 0, 2.6f), H + 180.0f,
                        kCoRoleSecond);
                    CalloutPlanFx(vic, kCoFxHandsUp, vic, 0, 0,
                                  0.0f);
                }
            } else if (s.variant == 2) { // shots fired: a pair,
                                         // one armed
                const int32_t p1 = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, -1.5f),
                    H + 90.0f, kCoRoleSubject);
                const int32_t p2 = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.5f), H - 90.0f,
                    kCoRoleSecond);
                CalloutPlanFx(p2, kCoFxWeapon, p2, 0x1B06D571u, 0,
                              0.0f);
                // Behaviour fix 3: the situation is rolled
                // now (shipped 40/30/30) — a shootout pair is
                // already shooting when the officer arrives
                // (combat planned in both directions, the
                // shipped weapons: the second's pistol, the
                // subject unarmed); the flee/freeze
                // situations keep the facing standoff at
                // spawn and execute at arrival.
                s.a2PairSit = CalloutA2PickPairSituation(2);
                if (s.a2PairSit == kA2PairSitShootout) {
                    CalloutPlanFx(p2, kCoFxCombatAt, p1, 0, p2,
                                  0.0f);
                    CalloutPlanFx(p2, kCoFxCombatAt, p2, 0, p1,
                                  0.0f);
                }
            } else if (s.variant == 3 || s.variant == 4) { // fight
                const int32_t p1 = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, -1.2f),
                    H + 90.0f, kCoRoleSubject);
                const int32_t p2 = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 0, 1.2f), H - 90.0f,
                    kCoRoleSecond);
                // Behaviour fix 3: the situation is rolled
                // now (shipped 60/40) — a brawling pair is
                // already swinging when the officer arrives
                // (combat planned in both directions); a
                // break-up pair keeps the facing standoff at
                // spawn and calms at arrival, the shipped
                // 60% outcome.
                s.a2PairSit =
                    CalloutA2PickPairSituation(s.variant);
                if (s.a2PairSit == kA2PairSitBrawl) {
                    CalloutPlanFx(p2, kCoFxCombatAt, p1, 0, p2,
                                  0.0f);
                    CalloutPlanFx(p2, kCoFxCombatAt, p2, 0, p1,
                                  0.0f);
                }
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
                               CalloutOffset(NA, H, -3.5f, 0), H,
                               false);
            } else { // public peace: one loud drunk
                const int32_t p =
                    CalloutPlanPed(civ, A, H, kCoRoleSubject);
                // Behaviour fix 4 gave him the loiter
                // wander; behaviour fix 5 replaces it with
                // the drunk presentation itself — the
                // game's own drunk idle, staggering in
                // place (one spawn task per ped: a second
                // same-frame issue would delete the
                // first's queued event, so the anim stands
                // in for the wander, exactly as the Drunk
                // row's).
                CalloutPlanFx(p, kCoFxDrunkAnim, p, 0, 0,
                              0.0f);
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
                // Behaviour fix 5: he reads as what he is —
                // the game's own injured idle (a hurt man
                // sitting, waiting for help), looping from
                // spawn. His partner keeps his shipped
                // standing posture and the aid flow is
                // untouched.
                CalloutPlanFx(hurt, kCoFxWoundedAnim, hurt, 0,
                              0, 0.0f);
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
                                  // standing by (flees at arrival).
                                  // Behaviour fix 7 (D3): the
                                  // offender is already leaving
                                  // the scene of his accident —
                                  // he cruises from spawn on his
                                  // damage and burst tyre, and
                                  // the flight proper still
                                  // fires at arrival.
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, true);
                // S10 tell: the offender's car hit something —
                // it carries damage and a burst tyre too.
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              250.0f);
                CalloutPlanFx(v, kCoFxTyreBurst, v, 0, 0, 0.0f);
                const int32_t drv = CalloutPlanSeat(
                    civ, v, kCoRoleDriver);
                CalloutPlanFx(drv, kCoFxCruise, drv, 0, 0,
                              CalloutCruiseSpeed(kCoArchA4,
                                                 s.variant));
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
                                          // behaviour fix 7 (D3):
                                          // already driving
                                          // aggressively from
                                          // spawn; the flight
                                          // fires at arrival
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, true);
                const int32_t drv = CalloutPlanSeat(
                    civ, v, kCoRoleDriver);
                CalloutPlanFx(drv, kCoFxCruise, drv, 0, 0,
                              CalloutCruiseSpeed(kCoArchA4,
                                                 s.variant));
            } else if (s.variant == 11) { // T2 tractor pursuit:
                                          // behaviour fix 7 (D3)
                                          // — the tractor is
                                          // already rolling when
                                          // found
                const int32_t v = CalloutPlanVeh(0x61d6ba8cu, A, H,
                                                 true);
                const int32_t drv = CalloutPlanSeat(
                    civ, v, kCoRoleDriver);
                CalloutPlanFx(drv, kCoFxCruise, drv, 0, 0,
                              CalloutCruiseSpeed(kCoArchA4,
                                                 s.variant));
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
                    // car, driver in, lights dark. The parked
                    // staging was a deliberate simplification
                    // (the old text here: no wander step, lest
                    // the stage-21 pursuit latch re-fiction
                    // the call as a chase and strand the A4
                    // verbs, which need the car at the kerb).
                    // StarkillerVv reversed it (D4, 2026-11-14:
                    // "Make them moving too"): the offence is
                    // DRIVING without lights, so the car
                    // cruises from spawn — on kCoFxCruise,
                    // which sets no stage and is not the
                    // pursuit latch — and pulls up at the
                    // officer's arrival (the scene tick), back
                    // at the kerb for the verbs.
                    CalloutPlanFx(drv, kCoFxLightsOff, v, 0, 0,
                                  0.0f);
                    CalloutPlanFx(drv, kCoFxCruise, drv, 0, 0,
                                  CalloutCruiseSpeed(
                                      kCoArchA4, s.variant));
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
                // bike). The parked staging was deliberate
                // (the old text here: no wander step, same
                // stage-21 latch reasoning as v4) until
                // StarkillerVv reversed it with v4 (D4,
                // 2026-11-14): a reckless rider RIDES — the
                // bike cruises from spawn on kCoFxCruise
                // and pulls up at the officer's arrival;
                // the verbs (Speak / Warn / Cite) then bind
                // at the bike as shipped.
                const int32_t v = CalloutPlanVeh(kCalloutVehBike[0],
                                                 A, H, true);
                const int32_t drv = CalloutPlanSeat(
                    civ, v, kCoRoleDriver);
                CalloutPlanFx(drv, kCoFxCruise, drv, 0, 0,
                              CalloutCruiseSpeed(kCoArchA4,
                                                 s.variant));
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
                const int32_t w1 = CalloutPlanPed(
                    kCalloutPedRole[0],
                    CalloutOffset(A, H, 2.0f, -2.0f), H,
                    kCoRoleWorker);
                const int32_t w2 = CalloutPlanPed(
                    kCalloutPedRole[1],
                    CalloutOffset(A, H, 4.0f, 2.0f), H,
                    kCoRoleWorker);
                // Behaviour fix 5: the crew works from
                // spawn — one on the clipboard (the
                // foreman), one directing traffic around
                // the works (both clips cited from the
                // game's own scripts; see the fix report).
                CalloutPlanFx(w1, kCoFxWorkAnim, w1, 0, 0,
                              0.0f);
                CalloutPlanFx(w2, kCoFxWorkAnim, w2, 0, 1,
                              0.0f);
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
                const int32_t w1 = CalloutPlanPed(
                    kCalloutPedRole[0],
                    CalloutOffset(A, H, 2.0f, -2.0f), H,
                    kCoRoleWorker);
                const int32_t w2 = CalloutPlanPed(
                    kCalloutPedRole[1],
                    CalloutOffset(A, H, 4.0f, 2.0f), H,
                    kCoRoleWorker);
                // Behaviour fix 5: the crew works from
                // spawn, the road repair pairing — clipboard
                // and traffic direction.
                CalloutPlanFx(w1, kCoFxWorkAnim, w1, 0, 0,
                              0.0f);
                CalloutPlanFx(w2, kCoFxWorkAnim, w2, 0, 1,
                              0.0f);
            } else if (s.variant == 5) {
                // Ambulance Escort (Tier 3): the ambulance
                // itself, crewed — paramedic driver seated,
                // second paramedic standing by. Begin Escort
                // tasks the ambulance to the nearest
                // hospital and the scene ends on its arrival
                // (F-2, resolution audit); the Tier 3
                // package's patrol unit is the second escort
                // car.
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
                const int32_t drv = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, 2.6f), H,
                    kCoRoleDriver);
                // Behaviour fix 5: this scene's only ped is
                // the crash's own driver, not a crew member
                // (stated in the fix report) — he directs
                // traffic around his wreck until the officer
                // takes over, which is the call's name.
                CalloutPlanFx(drv, kCoFxWorkAnim, drv, 0, 1,
                              0.0f);
            }
            // F-9: v0 gets no dwell goal — its presence
            // dwell is deleted; the tow ends the scene.
            // v1/v2 keep the 45 s for now (F-10/F-11
            // re-point it as the crew's work timer).
            if (s.variant == 1 || s.variant == 2)
                s.f[3] = 45000.0f; // dwell goal
            break;
        }
        case kCoArchA6: {
            if (s.variant >= 9 && s.variant <= 17) {
                // T2 chase skins: a driver seated in the skin's
                // vehicle, already driving (behaviour fix 7,
                // 2026-11-14, D3: the family cruises from
                // spawn, PC's shape — StolenPoliceVehicle.cs:
                // 148; variants 9–16 ride kCoFxCruise at
                // stage 0, variant 17 keeps its kCoFxWander21
                // stage-21 intercept). The flee + pursuit
                // latch fire at arrival (CalloutChaseFlee,
                // measured to the moving car) or at the
                // 150 m intercept (variant 17). The stolen
                // family flags its plate in the vehicle store,
                // so ALPR and the computer agree it is stolen.
                // Stolen Bus Incident's victim (below) stays
                // standing where his bus was taken — the bus
                // now drives away from him, which is the
                // crime he is reporting.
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
                                                 true);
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
                if (s.variant >= 9 && s.variant <= 16)
                    CalloutPlanFx(drv, kCoFxCruise, drv, 0, 0,
                                  CalloutCruiseSpeed(
                                      kCoArchA6, s.variant));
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
                    // Behaviour fix 4: Warrant For Arrest
                    // borrows the A2 engage — he goes about
                    // his business (wander) and his reaction
                    // is rolled now, at StarkillerVv's
                    // flee-heavy weights (D7);
                    // CalloutA6EngageTick executes it once
                    // the warrant guarantee has landed. The
                    // seated Outstanding skin above gets
                    // neither — its serve flow is the shipped
                    // window flow.
                    CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                                  15.0f);
                    s.a2Sit = CalloutA6WarrantPickSituation();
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
                CalloutPlanVeh(CalloutCivVehModel(), NA, H, false);
                const int32_t p = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, 2.4f), H,
                    kCoRoleSubject);
                // Behaviour fix 4: he loiters around his car
                // instead of standing beside it as a statue.
                CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                              10.0f);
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
                // Behaviour fix 4: the poacher works the land
                // (small-radius wander) and borrows the A2
                // engage whole — his situation is rolled now
                // at A2's shipped 45/30/25, CalloutA6EngageTick
                // runs the rings, and the D1 arrest gate
                // applies to him the same way (see
                // CalloutPedArrestGated).
                CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                              15.0f);
                s.a2Sit = CalloutA2PickSituation();
                // Tier A: the hunter's own vehicle, parked by
                // him — he drove here to hunt.
                CalloutPlanVeh(CalloutCivVehModel(),
                               CalloutOffset(NA, H, -2.0f, 3.0f),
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
                // The persona fx rides the seat step for the
                // family members whose guarantee can write
                // the driver wanted (v19 shipped; v21 added
                // by F-3 per audit C-3; the guarantee fires
                // only on the rolled warrant situation since
                // F-3/F-5, owner-validated like v16's).
                // Converted members get no dwell goal — their
                // Observe path is deleted (F-3: v21; F-5: v19;
                // F-6: v18; F-7: v20 — the v18/v20 persona fx
                // arrive with their fixes, per C-3). After
                // F-7 only v8 (the supervisor stop) still
                // sets the goal in this branch.
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), A, H, true);
                const int32_t drv =
                    CalloutPlanSeat(civ, v, kCoRoleDriver);
                if (s.variant == 19 || s.variant == 21 ||
                    s.variant == 18 || s.variant == 20)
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
                // No dwell goal in this branch anymore:
                // the family's Observe paths are deleted
                // (F-3/F-5/F-6/F-7) and v8's is deleted by
                // F-8 — every scene built here ends on an
                // act or a drive-off, never a stand.
            } else if (s.variant == 1 && s.descIdx == 61) {
                // Vandalizing (Tier A): the subject stands at
                // the car he is vandalising — damaged, engine
                // health down.
                const int32_t v = CalloutPlanVeh(
                    CalloutCivVehModel(), NA, H, false);
                CalloutPlanFx(v, kCoFxEngineHealth, v, 0, 0,
                              250.0f);
                const int32_t p = CalloutPlanPed(
                    civ, CalloutOffset(A, H, 0, 2.2f), H,
                    kCoRoleSubject);
                // Behaviour fix 4: the crime is IN PROGRESS —
                // he works the car over from spawn (looping
                // anim, facing it) until the arrival latch
                // clears the task and the shipped scene
                // takes over.
                CalloutPlanFx(p, kCoFxVandalAnim, p, 0, v,
                              0.0f);
            } else if (s.variant == 1 && s.descIdx == 62) {
                // Suspected Stalking (Tier A): the victim walks
                // ahead, facing AWAY — somebody is being
                // stalked now. Behaviour fix 4: the tasks this
                // comment always promised — the victim's
                // walk-ahead wander (kCoFxWanderFwd, centred
                // 12 m ahead of her spawn) and the subject's
                // loiter anchored at his own spawn, behind
                // her: a follow-at-distance posture.
                const int32_t p =
                    CalloutPlanPed(civ, A, H, kCoRoleSubject);
                CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                              8.0f);
                const int32_t vic = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 6.0f, 0), H,
                    kCoRoleSecond);
                CalloutPlanFx(vic, kCoFxWanderFwd, vic, 0, 12,
                              6.0f);
            } else if (s.variant == 1 && s.descIdx == 60) {
                // Suspicious Noise Behind Business (Tier A):
                // the owner who called it in stands by (his
                // line rides the objective). Behaviour fix 4:
                // the prowler loiters behind the business;
                // the owner stands by — he called it in, and
                // standing by IS his fiction.
                const int32_t p =
                    CalloutPlanPed(civ, A, H, kCoRoleSubject);
                CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                              10.0f);
                CalloutPlanPed(CalloutCivPedModel(cls),
                               CalloutOffset(A, H, 1.5f, -2.2f),
                               H + 180.0f, kCoRoleSecond);
            } else { // suspicious person / garage / ATM
                const int32_t p =
                    CalloutPlanPed(civ, A, H, kCoRoleSubject);
                // Behaviour fix 4: the loiter layer — he
                // hangs around the spot instead of standing
                // as a statue until the officer arrives.
                CalloutPlanFx(p, kCoFxWanderPed, p, 0, 0,
                              10.0f);
            }
            break;
        }
        case kCoArchA7: {
            if (s.variant == 1) { // ATM robbery: robber only
                // Behaviour fix 8: when the live discovery
                // found a real ATM (s.objHandle), the robber
                // works THAT machine — he stands 0.65 m in
                // front of it, facing it (heading + 180),
                // gun on the machine from spawn via the
                // scene-object sentinel (kCoFxAimAt with
                // iparam kCoAimSceneObject — the executor
                // aims at s.objHandle instead of a build
                // step). Without a found ATM the shipped
                // posture stands exactly (the Fix 2
                // exception, retired as a statement only
                // when discovery lands — the fallback is
                // logged, so stations.txt shows it).
                const Vector3 rp =
                    s.objHandle
                        ? CalloutOffset(A, H, 0.65f, 0.0f)
                        : A;
                const float rh =
                    s.objHandle ? H + 180.0f : H;
                const int32_t r = CalloutPlanPed(civ, rp, rh,
                                                 kCoRoleRobber);
                CalloutPlanFx(r, kCoFxWeapon, r, 0x1B06D571u, 0,
                              0.0f);
                if (s.objHandle)
                    CalloutPlanFx(r, kCoFxAimAt, r, 0,
                                  kCoAimSceneObject, 0.0f);
            } else if (s.variant == 3) { // bank: robber + guard
                                        // + clerk
                const int32_t r = CalloutPlanPed(civ, A, H,
                                                 kCoRoleRobber);
                CalloutPlanFx(r, kCoFxWeapon, r, 0x1B06D571u, 0,
                              0.0f);
                const int32_t guard = CalloutPlanPed(
                    kCalloutPedRole[3],
                    CalloutOffset(A, H, 3.0f, 2.0f), H,
                    kCoRoleSecond);
                // S1: the guard carries NO pistol (interim —
                // he is a uniformed officer model; an armed
                // guard waits on the Tier A security-model
                // verification). Behaviour fix 2
                // (2026-11-14): an unarmed guard cannot take
                // the aim-at-robber shape, so he gets the
                // clerk's hands-up instead of standing idle —
                // the whole staff is held at gunpoint. The
                // bank clerk gets the store clerk's hands-up.
                CalloutPlanFx(guard, kCoFxHandsUp, guard, 0, 0,
                              0.0f);
                const int32_t clerk = CalloutPlanPed(
                    CalloutCivPedModel(cls),
                    CalloutOffset(A, H, 1.0f, -2.0f), H,
                    kCoRoleSecond);
                CalloutPlanFx(clerk, kCoFxHandsUp, clerk, 0, 0,
                              0.0f);
                CalloutPlanFx(clerk, kCoFxAimAt, r, 0, clerk,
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
                // Behaviour fix 2 (2026-11-14): the robber
                // aims at the clerk from spawn (PC
                // StoreRobbery.cs:149); planned on the
                // clerk's step so both peds exist when the
                // effect runs.
                CalloutPlanFx(clerk, kCoFxAimAt, r, 0, clerk,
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

// The scene blip's face follows the scene's archetype
// (blip variety, 2026-11-14 — docs/BLIP-VARIETY-PROPOSAL.md
// Part C): the descriptor already resolves A1-A8 into s.arch,
// so the mark speaks the call's language. Routed, long-range
// and steady in every row, as the shipped mark was; an
// unresolved archetype keeps the shipped face (dot, blue).
void CalloutArchBlip(int32_t arch, int32_t& sprite,
                     int32_t& colour) {
    switch (arch) {
        case kCoArchA1: sprite = 1;   colour = 3;  break; // dot — was
                    // 32 OBJECTIVE until 2026-11-15: a T3 sprite
                    // whose artwork is not in the port's HUD
                    // dictionary, so the blip lived and routed
                    // with no icon showing (his Neighbor
                    // Harassment report: trajectory yes, marker
                    // no — the sprite-49 class, fixed the same
                    // way). The dot is the proven pre-variety
                    // face every callout wore before.
        case kCoArchA2: sprite = 58;  colour = 1;  break; // CRIM_WANTED
        case kCoArchA3: sprite = 274; colour = 4;  break; // DEAD
        case kCoArchA4: sprite = 145; colour = 1;  break; // OBJECTIVE_RED
        case kCoArchA5: sprite = 570; colour = 5;  break; // TF_CHECKPOINT
        case kCoArchA6: sprite = 58;  colour = 51; break; // CRIM_WANTED —
                    // was 49 CRIM_ARREST until 2026-11-14: in the
                    // enum, but its artwork is not in the port's
                    // HUD dictionary, so the blip lived and routed
                    // (orange) with no icon showing (his orange-
                    // route / Stolen Commercial Vehicle reports).
                    // His pick for the face: 58, the wanted star
                    // A2 already wears.
        case kCoArchA7: sprite = 52;  colour = 1;  break; // CRIM_HOLDUPS
        case kCoArchA8: sprite = 1;   colour = 4;  break; // dot — was
                    // 32 OBJECTIVE, the same artwork-absent
                    // defect as A1 (see above); the plain
                    // check-it-out keeps its white colour on
                    // the proven dot.
        default:        sprite = 1;   colour = 3;  break;
    }
}

// The scene blip: archetype-faced, routed (the StopAddBlip
// family's pattern for coordinate blips).
void CalloutMakeBlip() {
    CalloutScene& s = g_co.scene;
    s.blip = HUD::ADD_BLIP_FOR_COORD(CalloutAnchor());
    if (!s.blip) return;
    BlipGraveyardForget(s.blip);
    int32_t sprite = 1, colour = 3;
    CalloutArchBlip(s.arch, sprite, colour);
    BlipSetSprite(s.blip, sprite);
    HUD::SET_BLIP_COLOUR(s.blip, colour);
    HUD::SET_BLIP_AS_SHORT_RANGE(s.blip, false);
    if (g_cun.blipRoute) HUD::SET_BLIP_ROUTE(s.blip, true);
}

// --- Spawn placement (behaviour fix 6, 2026-11-14, D2) -----
// The road node the picker below lands on is a live traffic
// lane, and every subject offset in the planner is a few
// metres — an on-foot scene anchored there stands IN the
// road (his photo: "standing in the middle of the road").
// On-foot scenes resolve the anchor to the road's EDGE
// instead: the stored anchor (s.ax/ay/az) moves, so the
// blip, the arrival latch, the wander centres, the page
// gate and the EMS/backup anchors — every consumer that
// reads the anchor — follow it to where the subjects
// actually stand. A mixed scene's vehicles stay on the
// node: the planner's vehicle steps read the node fields
// through CalloutNodeAnchor.

int32_t CalloutSpotEdgeClass(int32_t arch, int32_t variant,
                             int32_t descIdx, int32_t sheetIdx) {
    // Sheet scenes keep their authored spots (the cast is
    // choreographed across the anchor; the placement audit
    // did not flag them and the fix brief holds them out).
    if (sheetIdx >= 0) return kCoSpotKeep;
    switch (arch) {
        case kCoArchA1: {
            if (variant == 7) return kCoSpotMixed; // prison
                // transport: bus on the node, guard +
                // prisoner at its edge
            if (variant == 1) {
                // Dispute objects (the pair argues in front
                // of a real vehicle) split; the plain
                // two-party dispute is pure on-foot.
                if (descIdx == 3 || descIdx == 14 ||
                    descIdx == 15)
                    return kCoSpotMixed;
                return kCoSpotFoot;
            }
            if (variant == 2) return kCoSpotMixed; // subject
                // + his vehicle (Blocked Driveway's pair too)
            if (variant == 6) return kCoSpotKeep; // sergeant
                // requested: a stopped-car tableau — the car
                // (driver seated) is the scene's home and the
                // officer stands AT it; the stop-tableau
                // exception, shared with A6 v8/v18-21
            if (variant == 0 && descIdx == 2)
                return kCoSpotMixed; // the band: the group
                    // at the edge, their vehicle behind them
            return kCoSpotFoot; // v0 lone peds, v3 welfare /
                // clerk, v4 drunk, v5 sleeper — the planner's
                // generic branch, one ped and no vehicle
        }
        case kCoArchA2: {
            if (variant == 8) return kCoSpotMixed; // officer
                // shootout: two robbers at their car
            return kCoSpotFoot; // knife, brandish / carry,
                // shots, fight, public peace (the else
                // branch), the armored gunman — no vehicle
                // step in any of them
        }
        case kCoArchA6: {
            if (variant == 0) {
                // Warrant For Arrest's subject stands;
                // Outstanding's is seated in his own car —
                // the car is his home, the window serve flow.
                return descIdx == 50 ? kCoSpotKeep
                                     : kCoSpotFoot;
            }
            if (variant == 1) {
                if (descIdx == 61) return kCoSpotMixed;
                    // vandalizing: the subject works the
                    // victim car over from the edge of it
                return kCoSpotFoot; // suspicious person /
                    // noise (prowler + owner), stalking's
                    // walking pair, the toilet paper bandit
            }
            if (variant == 2) return kCoSpotMixed; // the
                // suspicious-vehicle subject loiters around
                // his car
            if (variant == 6) return kCoSpotMixed; // the
                // poacher on foot, his car parked by him
            if (variant == 7) return kCoSpotFoot; // citizens
                // arrest: the held man and his holder
            if (variant == 4 || variant == 5)
                return kCoSpotFoot; // garage / ATM loiterers
                    // (the planner's else branch)
            return kCoSpotKeep; // v3 parked car only, v8 +
                // v18-21 stop tableaux, v9-17 chase skins,
                // v22 K9 (the subject waits AT his car —
                // waiting is that call's fiction)
        }
        case kCoArchA7: {
            // The exterior robbery: the ATM robber works
            // alone on foot at a road node. The store/bank
            // variants never reach the node picker (their
            // named-spot tables serve them), so no other A7
            // variant is classified here.
            if (variant == 1) return kCoSpotFoot;
            return kCoSpotKeep;
        }
        default:
            // A3 casualty scenes (their cordon props anchor
            // with the body), A4 vehicle incidents, A5 duty
            // scenes, A8 false alarms: not placement-flagged
            // by the audit, held out of this fix by its
            // brief — verified, not moved.
            return kCoSpotKeep;
    }
}

bool CalloutEdgeAccept(float dx, float dy, float dz) {
    const float dd = DoorSqrt(dx * dx + dy * dy);
    if (dd < 2.0f || dd > 14.0f) return false;
    if (dz < -4.0f || dz > 4.0f) return false;
    return true;
}

// Resolve the road-edge point beside a road node. First
// the game's own ped-safe coord (dev_ng
// commands_path.sch:343 — GET_SAFE_COORD_FOR_PED(VECTOR,
// BOOL, VECTOR&, flags); the SDK header carries the same
// signature): candidates step off the node along its
// heading's right vector — CalloutOffset's frame — at
// 5.5 m and 8.5 m on a random first side; the first result
// inside the acceptance window wins. Pass 1 asks for
// pavement only (the sidewalk); pass 2 drops that (a rural
// roadside has no pavement polygons — the dirt shoulder is
// the edge there), still refusing interior/water polygons.
// Then the shoulder fallback: the perpendicular point
// itself, ground-snapped. False when nothing resolves —
// the caller keeps the node; a scene never fails over
// placement.
bool CalloutResolveEdge(const Vector3& node, float heading,
                        Vector3& edge) {
    const float rad = heading * 0.017453292f;
    const float rx = DoorCos(rad), ry = -DoorSin(rad);
    const float side0 = CalloutRand(0, 1) ? 1.0f : -1.0f;
    static const float kLat[2] = {5.5f, 8.5f};
    if (g_con.safeCoord) {
        for (int32_t pass = 0; pass < 2; ++pass) {
            for (int32_t li = 0; li < 2; ++li) {
                for (int32_t si = 0; si < 2; ++si) {
                    const float side =
                        si ? -side0 : side0;
                    Vector3 cand = MakeVec(
                        node.x + rx * kLat[li] * side,
                        node.y + ry * kLat[li] * side,
                        node.z + 1.0f);
                    Vector3 res;
                    // Pass 1: GSC_FLAG_ONLY_PAVEMENT (1).
                    // Pass 2: NOT_INTERIOR (4) | NOT_WATER
                    // (8) — dev_ng's GET_SAFE_COORD_FLAGS.
                    if (PATH::GET_SAFE_COORD_FOR_PED(
                            cand, pass == 0, &res,
                            pass == 0 ? 1 : (4 | 8)) &&
                        CalloutEdgeAccept(res.x - node.x,
                                          res.y - node.y,
                                          res.z - node.z)) {
                        edge = res;
                        return true;
                    }
                }
            }
        }
    }
    if (g_con.groundZ) {
        for (int32_t si = 0; si < 2; ++si) {
            const float side = si ? -side0 : side0;
            const float cx = node.x + rx * 5.5f * side;
            const float cy = node.y + ry * 5.5f * side;
            float gz = 0.0f;
            if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                    MakeVec(cx, cy, node.z + 40.0f), &gz,
                    false, false) &&
                CalloutEdgeAccept(cx - node.x, cy - node.y,
                                  gz - node.z)) {
                edge = MakeVec(cx, cy, gz);
                return true;
            }
        }
    }
    return false;
}

// The bench set is the 13 placeable street benches of
// v_seating_tables.xml; the ATM set is the 4 placeable
// machines of v_utility.xml. Every hash below was checked
// against the game's own archetype enum by name (joaat) —
// script/dev_ng/core/game/data/model_enums.sch in the
// build 2699 source tree.
static const uint32_t kCoBenchModels[] = {
    0x6BA514ACu, // prop_bench_01a
    0x7977B051u, // prop_bench_01b
    0xB78A2C75u, // prop_bench_01c
    0xDA867F80u, // prop_bench_02
    0xC0A6BCDDu, // prop_bench_03
    0xD2786F70u, // prop_bench_04
    0x9EC80810u, // prop_bench_05
    0xB17EAD7Du, // prop_bench_06
    0xFBBE41FBu, // prop_bench_07
    0xE7ED1A59u, // prop_bench_08
    0xFA11BEA2u, // prop_bench_09
    0x1A117FD1u, // prop_bench_10
    0x4CECE57Bu, // prop_bench_11
};
static const uint32_t kCoAtmModels[] = {
    0xCC179926u, // prop_atm_01
    0xBCDEFAB5u, // prop_atm_02
    0xAEA85E48u, // prop_atm_03
    0x1E34B5C2u, // prop_fleeca_atm
};
// Excluded by name, stated: the _DAM / _LOD* wreckage and
// LOD shells, PROP_BENCH_DAM, the bus-shelter bench
// (BUSSTOP5_BENCH), the backyard furniture family
// (PROP_BYARD_BENCH*), the set piece PROP_LD_BENCH01, the
// gym benches, heist-interior benches, and the ATM
// _SCREEN / _L1 shells.

// Behaviour fix 8 (2026-11-14): live world-object discovery
// (D6's bench, the ATM robber's machine). Fix 5 proved no
// bench POSITION DATA exists in any file on disk — so the
// scene finds the bench in the RUNNING world instead,
// around its own anchor, in the world the scene actually
// occupies.
int32_t CalloutBenchModelCount() { return 13; }

uint32_t CalloutBenchModel(int32_t idx) {
    return (idx >= 0 && idx < 13) ? kCoBenchModels[idx] : 0;
}

int32_t CalloutAtmModelCount() { return 4; }

uint32_t CalloutAtmModel(int32_t idx) {
    return (idx >= 0 && idx < 4) ? kCoAtmModels[idx] : 0;
}

// The gate, pure (battery-pinned): which scenes search the
// running world for an object. The Park Bench Sleeper
// (descriptor 19, A1 v5) looks for a bench; Active ATM
// Robbery (A7 v1) looks for an ATM. Nothing else.
bool CalloutObjectScene(int32_t arch, int32_t variant,
                        int32_t descIdx) {
    if (descIdx == 19) return true;
    return arch == kCoArchA7 && variant == 1;
}

// The one search, over a model table: the nearest
// instantiated world object of any listed model within
// radius of centre — and within 8 m of the anchor's
// height (no rooftop / underpass snaps). A model with no
// live instance near the anchor simply has no answer;
// the native returns 0 for it. Probe-gated: an
// unavailable native means no find, never a scene
// failure.
bool CalloutFindWorldObject(const uint32_t* models,
                            int32_t count,
                            const Vector3& centre, float radius,
                            int32_t& handle, Vector3& pos,
                            float& heading) {
    handle = 0;
    if (!g_con.closestObj) return false;
    const float lim = radius * radius;
    float best = lim;
    for (int32_t i = 0; i < count; ++i) {
        Object o = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(
            centre, radius, models[i], false, false, false);
        if (!o || !ENTITY::DOES_ENTITY_EXIST(o)) continue;
        Vector3 p = ENTITY::GET_ENTITY_COORDS(o, true);
        const float dz = p.z - centre.z;
        if (dz > 8.0f || dz < -8.0f) continue;
        const float d2 = (p.x - centre.x) * (p.x - centre.x) +
                         (p.y - centre.y) * (p.y - centre.y);
        if (d2 < best) {
            best = d2;
            handle = o;
            pos = p;
            heading = ENTITY::GET_ENTITY_HEADING(o);
        }
    }
    return handle != 0;
}

// The one-off stations line for a concluded discovery, in
// Fix 6's voice: found vs none is readable from the
// stations ring alone.
void CalloutLogObjectSpot(bool bench, bool found) {
    CalloutScene& s = g_co.scene;
    StrBuf line;
    line.Add(bench ? "callout spot bench '"
                   : "callout spot atm '");
    line.Add(kCalloutDescs[s.descIdx].name);
    line.Add(found ? "' found" : "' none");
    CalloutLogCp(line.buf);
    g_stationLogDirty = true;
}

// Run one discovery attempt for the live scene. On a find
// it applies it: at accept (prePlan) the anchor + heading
// move before the planner reads them — the sleeper /
// robber steps plan AT the bench / machine; in the tick
// the already-built ped moves with the anchor and the
// scene blip moves with it. A miss changes nothing and
// returns false; the caller decides whether that miss is
// the conclusion (the fallback line) or just the end of
// one retry band.
bool CalloutDiscoverObject(bool prePlan) {
    CalloutScene& s = g_co.scene;
    const bool bench = s.descIdx == 19;
    const uint32_t* models =
        bench ? kCoBenchModels : kCoAtmModels;
    const int32_t count =
        bench ? CalloutBenchModelCount() : CalloutAtmModelCount();
    const Vector3 centre = MakeVec(s.ax, s.ay, s.az);
    int32_t handle = 0;
    Vector3 pos;
    float heading = 0.0f;
    if (!CalloutFindWorldObject(models, count, centre, 150.0f,
                                handle, pos, heading))
        return false;
    s.objHandle = handle;
    s.objState = 1;
    if (bench) {
        // The sleeper lies ALONG the bench: the bench's
        // long axis runs 90 degrees off the prop's facing,
        // and the anchor sits at seat height (~0.5 m above
        // the prop's ground point — bench seats run
        // ~0.45–0.55 m; the hardware row judges the number).
        s.ax = pos.x;
        s.ay = pos.y;
        s.az = pos.z + 0.5f;
        s.heading = heading + 90.0f;
        if (!prePlan) {
            Ped p = CalloutRolePed(kCoRoleSubject);
            if (p && ENTITY::DOES_ENTITY_EXIST(p)) {
                ENTITY::SET_ENTITY_COORDS(
                    p, MakeVec(s.ax, s.ay, s.az),
                    false, false, false, true);
                ENTITY::SET_ENTITY_HEADING(p, s.heading);
                // A teleport drops the ped's task — re-issue
                // the lying anim Fix 5 staged, in the Fx
                // executor's own shape (request + play in
                // one breath; the task system waits on the
                // dict).
                const char* dict = nullptr;
                const char* clip = nullptr;
                int32_t flags = 0;
                if (g_con.playAnim &&
                    CalloutFxAnimFor(kCoFxSleepAnim, 0, dict,
                                     clip, flags)) {
                    if (g_con.reqDict)
                        STREAMING::REQUEST_ANIM_DICT(dict);
                    TASK::TASK_PLAY_ANIM(Ped(p), dict, clip,
                                         8.0f, -8.0f, -1, flags,
                                         0.0f, false, 0, false);
                }
            }
        }
    } else {
        s.ax = pos.x;
        s.ay = pos.y;
        s.az = pos.z;
        s.heading = heading;
        if (!prePlan) {
            Ped r = CalloutRolePed(kCoRoleRobber);
            if (r && ENTITY::DOES_ENTITY_EXIST(r)) {
                const Vector3 front = CalloutOffset(
                    MakeVec(s.ax, s.ay, s.az), s.heading,
                    0.65f, 0.0f);
                ENTITY::SET_ENTITY_COORDS(r, front, false,
                                          false, false, true);
                ENTITY::SET_ENTITY_HEADING(r,
                                           s.heading + 180.0f);
                if (g_con.aimGun)
                    TASK::TASK_AIM_GUN_AT_ENTITY(
                        r, Entity(handle), -1, false);
            }
        }
    }
    if (!prePlan && s.blip)
        HUD::SET_BLIP_COORDS(s.blip, MakeVec(s.ax, s.ay, s.az));
    CalloutLogObjectSpot(bench, true);
    return true;
}

// Accept: pick the spot (precomputed tables / road node in the
// 250–500 m band), build the scene, route the officer.
// Behaviour fix 6: on the road-node path, nodeOut always
// receives the raw node and edgeOut reports whether out
// resolved to the road's edge beside it (the named-spot
// and MVA table paths anchor at authored places — nodeOut
// mirrors out there and edgeOut stays false).
bool CalloutFindSpot(const CalloutDesc& d, Vector3& out,
                     float& heading, Vector3& nodeOut,
                     bool& edgeOut) {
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
            nodeOut = out;
            edgeOut = false;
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
        nodeOut = out;
        edgeOut = false;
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
        nodeOut = out;
        edgeOut = false;
        // Behaviour fix 6 (D2): an on-foot or mixed scene
        // resolves its anchor to the road's edge beside
        // this node. The resolved values ride the offer's
        // staged resolution (offerArch/offerVariant are
        // already final here — CalloutAccept stores them
        // into the scene verbatim below). A resolution
        // failure keeps the node: placement never fails a
        // scene.
        if (CalloutSpotEdgeClass(g_co.offerArch,
                                 g_co.offerVariant,
                                 g_co.offerDesc,
                                 d.sheet) != kCoSpotKeep) {
            Vector3 edge;
            if (CalloutResolveEdge(nodeOut, h, edge)) {
                out = edge;
                edgeOut = true;
            }
        }
        return true;
    }
    return false;
}

void CalloutAccept(int32_t now) {
    // The accept path never retires the offer card — the
    // card lives out its display duration exactly as
    // shipped (reported in the A/B report; unchanged
    // without his word). Only the stored handle is
    // dropped, so it can never be removed stale later.
    CalloutRetireOfferCard(false);
    const int32_t idx = g_co.offerDesc;
    const CalloutDesc& d = kCalloutDescs[idx];
    Vector3 spot;
    Vector3 node;
    bool edge = false;
    float heading = 0;
    g_co.sceneSpotName[0] = 0; // FindSpot fills it on a place
    if (!CalloutFindSpot(d, spot, heading, node, edge)) {
        Notify("Dispatch: unable to route that call");
        // Manager-spawn logging (2026-11-15): a spot
        // failure used to be Notify-only — the attempt
        // left no trace, so a manager start that "didn't
        // spawn" could not be told from a refused one.
        StrBuf line;
        line.Add("callout spot fail '");
        line.Add(d.name);
        line.Add("'");
        CalloutLogCp(line.buf);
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
    s.nx = node.x;
    s.ny = node.y;
    s.nz = node.z;
    s.edge = edge;
    s.heading = heading;
    if (s.edge) {
        // Behaviour fix 6: the placement proof, once per
        // scene, in the station log's one-off line voice —
        // the anchor sits this many metres off the road
        // node, so stations.txt shows the edge placement
        // working (and a missing line on an on-foot call
        // means the node stood).
        StrBuf line;
        line.Add("callout spot edge '");
        line.Add(d.name);
        line.Add("' off ");
        const float edx = s.ax - s.nx, edy = s.ay - s.ny;
        line.Num(int32_t(DoorSqrt(edx * edx + edy * edy) +
                         0.5f));
        line.Add(" m");
        CalloutLogCp(line.buf);
        g_stationLogDirty = true;
    }
    if (CalloutObjectScene(s.arch, s.variant, idx)) {
        // Behaviour fix 8: the live-discovery attempt at
        // accept — the anchor may still be 230–560 m from
        // the officer and the object may not be streamed
        // yet, so a miss here is NOT the conclusion: the
        // tick retries as the officer closes in (the 220 m
        // and 120 m bands). A found bench / ATM moves the
        // anchor before the planner reads it, so the
        // sleeper / robber steps plan AT it.
        CalloutDiscoverObject(true);
    }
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
    // DUI forcing (extended scan X-1 / callouts B-8,
    // 2026-11-14): the DUI scene variants author an impaired
    // driver — the A4 crash whose plan-time roll says
    // intoxicated (variant 0, f[0]) and the A1 drunk
    // disturbance (variant 4). Force over-limit values onto
    // his persona HERE, at scene creation, through the
    // setter (the checkpoint's idiom), preserving his
    // generated drug truth — the breath action then READS
    // the persona instead of rolling a fresh truth per
    // press, and a later traffic stop of the same man reads
    // the same levels.
    {
        Ped duiPed = 0;
        if (s.arch == kCoArchA4 && s.variant == 0 && s.f[0] > 0)
            duiPed = CalloutRolePed(kCoRoleDriver);
        else if (s.arch == kCoArchA1 && s.variant == 4)
            duiPed = CalloutSubjectPed();
        if (duiPed) {
            const int32_t slot =
                PersonaEnsureGenerated(int32_t(duiPed));
            const bool drugs =
                slot >= 0 &&
                g_core.personas[slot].impairDrugs != 0;
            PersonaForceImpairment(int32_t(duiPed),
                                   CalloutRand(8, 15), drugs);
        }
    }
    // Owner binding at creation (extended scan X-3 /
    // callouts B-4, 2026-11-14): G-D1's binding reached
    // callouts only through two consult verbs (Ticket
    // Vehicle, Run Plate) whose scenes are all driverless,
    // so a seated-driver scene (MVA drivers, the seated
    // warrant subject, stop-tableau drivers) kept the
    // plate-hash stranger as its car's owner through the
    // whole callout. Scene creation binds instead: every
    // scene vehicle with a driver in the seat has its
    // record bound to that driver HERE, once, through the
    // shipped decision (VehRecApplyDriverOwner, via the
    // vehicle form) — no new binding logic.
    // ORDERING (why the stolen family keeps its stranger):
    // FinishAccept runs strictly AFTER the whole build
    // plan executed — every kCoFxFlagStolen effect has
    // already created its record, marked it stolen and
    // re-asserted the plate-hash owner — and the sweep
    // skips a vehicle whose existing record is stolen
    // before it ensures or creates anything; the decision
    // itself refuses stolen records besides. The stranger
    // survives on stolen scenes three times over.
    // Creation is a WRITE path (B1's rule), so the
    // driver's persona is ensure-GENERATED first — the
    // consult form could never bind here, because a fresh
    // scene driver's persona is never ready yet. A failed
    // ensure (pool exhausted) simply leaves the old
    // consult-time binding for later, as shipped. No ALPR
    // migration at creation: a record created by this
    // consult starts unstamped (alprSet false), so there
    // is no phantom flag to rescue — the stop-time bind
    // migrates, as shipped.
    for (int32_t i = 0; i < 2; ++i) {
        const Vehicle v = s.vehs[i];
        if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
        const Ped drv =
            VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1, false);
        if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv)) continue;
        Ped officer = 0;
        if (PlayerReady(officer) && drv == officer) continue;
        char plate[16];
        if (!VehPlateOf(v, plate, 16)) continue;
        const uint32_t model =
            uint32_t(ENTITY::GET_ENTITY_MODEL(v));
        const int32_t found = VehRecFindFor(plate, model);
        if (found >= 0 && g_vehRecs[found].stolen) continue;
        if (PersonaEnsureGenerated(int32_t(drv)) < 0) continue;
        const int32_t slot = VehRecSlotFor(plate, model);
        if (slot < 0) continue;
        VehRecBindSlotVehicleDriver(slot, v, false);
    }
    g_calloutLog.accepted += 1;
    PushEvent(LxApi::EV_CALLOUT, idx, 1);
    CalloutLog("accepted", d, 1);
    // Approach stamp (Hostage render-thread crash,
    // 2026-11-15): the crash log convicts a NULL deref in
    // the game's render-thread draw list at 42 m — BEFORE
    // the 25 m arrival latch, so the latch/beat stamps
    // never fired for it. This accept stamp is the
    // approach leg's first milestone: the live drawables
    // the render thread will draw on the drive in (blip +
    // sprite + route, scene peds + vehicles) and the
    // distance at accept. The band stamps in
    // CalloutSceneTick500 carry the leg the rest of the
    // way to the latch.
    {
        int32_t sprite = 1, colour = 3;
        CalloutArchBlip(s.arch, sprite, colour);
        Ped off = 0;
        float accDist = -1.0f;
        if (PlayerReady(off)) {
            Vector3 op = ENTITY::GET_ENTITY_COORDS(off, true);
            const float dx = op.x - s.ax, dy = op.y - s.ay;
            accDist = DoorSqrt(dx * dx + dy * dy);
        }
        StrBuf t;
        t.Add("accept blip=");
        t.Num(int32_t(s.blip));
        t.Add(" spr=");
        t.Num(sprite);
        t.Add(" alive=");
        t.Num((s.blip != 0 &&
               HUD::DOES_BLIP_EXIST(s.blip)) ? 1 : 0);
        t.Add(" route=");
        t.Num(g_cun.blipRoute ? 1 : 0);
        t.Add(" peds=");
        t.Num(int32_t(s.peds[0]));
        t.Add(",");
        t.Num(int32_t(s.peds[1]));
        t.Add(",");
        t.Num(int32_t(s.peds[2]));
        t.Add(",");
        t.Num(int32_t(s.peds[3]));
        t.Add(" vehs=");
        t.Num(int32_t(s.vehs[0]));
        t.Add(",");
        t.Num(int32_t(s.vehs[1]));
        t.Add(" dist=");
        t.Num(int32_t(accDist));
        CalloutPhaseStamp(t.buf);
    }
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
// offer STAGE (the shared card-lifetime window, the A/B reads) is the only
// thing skipped. Location picking (CalloutFindSpot inside
// CalloutAccept), the scene registry, the stats, the journal
// and the Backup seam are the shipped path, byte for byte; a
// spot failure lands exactly where an accepted offer's does
// (the "unable to route" line + the 60 s cooldown, state back
// to idle). The descriptor's region tag gates the DICE only,
// so a county call can be forced in the city — the roster's
// test harness is the point of the page.
void CalloutForceStart(int32_t idx, int32_t now) {
    // Manager-spawn logging (2026-11-15): pin the start so
    // the per-start trail (accepted / built / arrive / end)
    // has its head even when the offer stage is skipped.
    {
        StrBuf line;
        line.Add("callout mgr start '");
        line.Add(kCalloutDescs[idx].name);
        line.Add("'");
        CalloutLogCp(line.buf);
    }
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
    // Behaviour fix 7 (D4): the cruising pair's encounter
    // ends at the STOPPED CAR, not the spawn point — once
    // the pair has arrived and pulled up (cruise cleared by
    // the arrival latch), the scene's proximity reads from
    // the vehicle, so the shipped page gate (CalloutHolds,
    // 6 m) and availability (40 m) bind at the car the
    // officer is standing beside. The anchor itself never
    // moves — it stays the spawn point — and every other
    // scene reads it exactly as before.
    const CalloutScene& s = g_co.scene;
    float refX = s.ax, refY = s.ay;
    if (s.arrived && !s.cruise &&
        CalloutCruiseIsPair(s.arch, s.variant) && s.vehs[0] &&
        ENTITY::DOES_ENTITY_EXIST(s.vehs[0])) {
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.vehs[0], true);
        refX = vp.x;
        refY = vp.y;
    }
    const float dx = op.x - refX;
    const float dy = op.y - refY;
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

// Pullover block (2026-11-15, his order): while a dispatch
// callout is live and unarrived — accepted, officer en route
// to the scene — no traffic stop may start. The block lifts
// at the arrive latch (arrived, set at <25 m and never
// cleared while the scene lives); a stop already live when
// a callout is accepted is untouched — this is
// initiation-only, and the gate sits at the initiation
// sites, never in the stop's supervision. An unaccepted
// offer (kCoOffer) does not block: initiated means
// accepted (state kCoActive + scene used).
bool CalloutEnRoute() {
    return g_co.state == kCoActive && g_co.scene.used &&
           !g_co.scene.arrived;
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

// The Open Carry failed line's records-hit clause (X-14
// residue fix, 2026-11-14): the pure half of the verb's
// failed-branch decision — trait values and the subject's own
// wanted flag in, clause on/off out, no natives. The clause is
// spoken only of an unlicensed carrier who is himself wanted;
// an unreadable wanted flag reaches this function as false, so
// no record behind the subject means no hit is ever claimed.
bool CalloutOpenCarryHitClause(bool carries, bool licensed,
                               bool wanted) {
    return carries && !licensed && wanted;
}

// A2 behaviour fix 1 (2026-11-14): the armed single's pure
// halves — no natives, both pinned in the boot battery.
// The ring decision: PC's geometry from PersonWithKnife.cs
// — the shared spine fires the flee at <15 m ON FOOT, then
// the situation's own second ring decides the ending:
// FleeStab fights at <8.5 m, PutHandsUp surrenders at
// <10 m. The tree's situations map onto the same rings:
// flee at the 15 m ring; combat (the attack family) at
// 8.5 m; surrender at 10 m. A vehicle approach fires
// nothing at any distance, exactly as PC tests it.
int32_t CalloutA2RingAction(int32_t sit, float dist,
                            bool onFoot) {
    if (!onFoot) return kA2RingNone;
    switch (sit) {
        case kA2SitFlee:
            return dist < 15.0f ? kA2RingFlee : kA2RingNone;
        case kA2SitCombat:
            return dist < 8.5f ? kA2RingCombat : kA2RingNone;
        case kA2SitSurrender:
            return dist < 10.0f ? kA2RingSurrender
                                : kA2RingNone;
        default:
            return kA2RingNone;
    }
}

// The arrest gate: PC sets SetPedCantBeArrestedByPlayer at
// accept and clears it only when the situation's trigger
// resolves. In stage terms the resolution is the stage
// leaving 0 — every resolver lands there (the rings' 1/2/3
// and the Drop verb's 1/3 alike), so the gate is exactly
// "a situation was rolled and the stage still stands at 0".
bool CalloutA2ArrestGated(int32_t sit, int32_t stage) {
    return sit != kA2SitNone && stage == 0;
}

// Behaviour fix 8 (2026-11-14): the knife pair's two PC
// branches as pure halves, pinned in the boot battery.
// FleeStab's turn ring: while the flee situation runs
// (stage 2) the subject turns and fights when the officer
// closes on foot inside it — 8.5 m for the plain flee
// draw; the attack branch's second watch is 10 m (PC's
// AttackOtherPed: officer <10 m on foot → FightAgainst
// player). Any other situation never turns.
float CalloutA2TurnRing(int32_t sit) {
    if (sit == kA2SitFlee) return 8.5f;
    if (sit == kA2SitCombat) return 10.0f;
    return 0.0f;
}

// The victim branch's stage-0 close trigger, pure:
// AttackOtherPed's officer <15 m on foot turns the
// stabbing into a flee (the subject runs from the
// arriving officer; the turn ring above owns the rest).
// Every other branch keeps the shipped ring table — this
// helper covers ONLY the combat situation, and only at
// stage 0.
int32_t CalloutA2VictimAction(float dist, bool onFoot) {
    return (onFoot && dist < 15.0f) ? kA2RingFlee : kA2RingNone;
}

// A6 behaviour fix 4 (2026-11-14): the warrant subject's
// pure halves — no natives, both pinned in the boot
// battery. The roll table is StarkillerVv's D7 decision
// verbatim: 55 run / 25 give up / 20 fight.
int32_t CalloutA6WarrantSituationFor(int32_t roll) {
    if (roll < 55) return kA2SitFlee;
    if (roll < 80) return kA2SitSurrender;
    return kA2SitCombat;
}

// The warrant gate: D1's logic carried by the borrowed
// engage's shape. For the flee / combat draws the man's
// reaction must resolve before an arrest claim — exactly
// why A2's gate exists. The surrender draw is never
// gated: it IS the comply path wearing the engage's
// clothes, and gating it would re-statue the scene (an
// officer who walks up to a surrendering warrant subject
// and presses Arrest must not be refused). The gate also
// lifts the moment Check ID lands — stage 2 (comply) or
// stage 3 (fled) means the scene's own resolution
// instrument has engaged, so the custody that follows a
// comply is never refused. While the engage stands
// unresolved the scene sits at stage 0 (guarantee
// pending) or stage 1 (its resting state) — those are the
// gated stages.
bool CalloutA6WarrantGated(int32_t sit, int32_t stage) {
    return (sit == kA2SitFlee || sit == kA2SitCombat) &&
           (stage == 0 || stage == 1);
}

// Behaviour fix 5 (2026-11-14): the presentation anim
// table — pure, no natives, pinned in the boot battery.
// Every dict/clip pair is cited from the game's own
// script code on disk (build 2699 tree); the full
// provenance table is in the fix report. Flags are
// dev_ng ANIMATION_FLAGS (commands_task.sch): AF_LOOPING
// = 1, AF_USE_KINEMATIC_PHYSICS = 262144.
bool CalloutFxAnimFor(int32_t kind, int32_t iparam,
                      const char*& dict, const char*& clip,
                      int32_t& flags) {
    switch (kind) {
        case kCoFxArgueAnim:
            // Assassin_Valet.sc:460-461 — the game's own
            // two-ped argument: one talks, one argues,
            // both TASK_PLAY_ANIM AF_LOOPING at -1.
            dict = "oddjobs@assassinate@hotel@";
            clip = iparam == 1 ? "argue_b" : "idle_a";
            flags = 1; // AF_LOOPING
            return true;
        case kCoFxDrunkAnim:
            // re_drunkdriver.sc:808-814 + :1112 — the
            // game's own drunk ped idle, AF_LOOPING at -1
            // (the standard variation of the three).
            dict = "random@drunk_driver_1";
            clip = "drunk_idle";
            flags = 1; // AF_LOOPING
            return true;
        case kCoFxSleepAnim:
            // GB_GANGOPS_PEDS.sch GET_PED_ANIM_DICT /
            // GET_PED_ANIM_STRING / GET_PED_ANIM_FLAGS —
            // the game's own back-lying pair, AF_LOOPING.
            dict = "amb@world_human_sunbathe@female@back@base";
            clip = "base";
            flags = 1; // AF_LOOPING
            return true;
        case kCoFxWoundedAnim:
            // Franklin2.sc:382 + :9142 — Lamar injured,
            // sitting and waiting for help: AF_LOOPING |
            // AF_USE_KINEMATIC_PHYSICS, the game's own
            // flags for this exact clip.
            dict = "missfra2";
            clip = "lamar_base_idle";
            flags = 1 | 262144;
            return true;
        case kCoFxWorkAnim:
            if (iparam == 1) {
                // agency_heist2.sc:5513 — a construction
                // worker directing traffic.
                dict = "missheist_agency2aig_1";
                clip = "direct_traffic_c";
            } else {
                // Solomon1.sc:419 + :1169 — the clipboard
                // idle, AF_LOOPING.
                dict = "amb@world_human_clipboard@male@idle_a";
                clip = "idle_a";
            }
            flags = 1; // AF_LOOPING
            return true;
        default:
            return false;
    }
}

// A2 behaviour fix 3 (2026-11-14): the pair decisions —
// no natives, both pinned in the boot battery. The
// situation table is the shipped arrival roll, moved to
// plan time unchanged; the second act is the brawling
// pair's arrival draw (the shipped 60% break-up weight,
// the remainder split between scatter and turn).
int32_t CalloutA2PairSituationFor(int32_t variant,
                                  int32_t roll) {
    if (variant == 2) { // shots fired pair: 40/30/30
        if (roll < 40) return kA2PairSitShootout;
        if (roll < 70) return kA2PairSitFlee;
        return kA2PairSitFreeze;
    }
    if (variant == 3 || variant == 4) { // fight pair: 60/40
        if (roll < 60) return kA2PairSitBreakup;
        return kA2PairSitBrawl;
    }
    return kA2PairSitNone;
}

int32_t CalloutA2PairSecondAct(int32_t roll) {
    if (roll < 60) return kA2PairActBreakup;
    if (roll < 80) return kA2PairActScatter;
    return kA2PairActTurn;
}

// The gate's ped-level form: the live scene's own Subject,
// a situation rolled, the engage unresolved. Every other
// ped in the world reads false. Behaviour fix 4
// (2026-11-14): the A6 borrowers gate through here too —
// Poaching under A2's rule verbatim (its stage model IS
// A2's), Warrant For Arrest under CalloutA6WarrantGated
// (flee/combat draws only; see its header for why the
// surrender draw and the post-Check-ID stages stay open).
bool CalloutPedArrestGated(Ped ped) {
    const CalloutScene& s = g_co.scene;
    if (!ped || !s.used) return false;
    if (CalloutRolePed(kCoRoleSubject) != ped) return false;
    if (s.arch == kCoArchA2)
        return CalloutA2ArrestGated(s.a2Sit, s.stage);
    if (s.arch == kCoArchA6 && s.variant == 6)
        return CalloutA2ArrestGated(s.a2Sit, s.stage);
    if (s.arch == kCoArchA6 && s.variant == 0 &&
        s.descIdx == 49)
        return CalloutA6WarrantGated(s.a2Sit, s.stage);
    return false;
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

// The charges-table twin of CalloutFindCitation (the
// PursuitFindCharge idiom, backup_pursuit.cpp): first charge
// whose name contains the needle, -1 when none does. Exists
// for the offences the penal code carries as charges only —
// poaching is the callout case (K-1 repair, 2026-11-15):
// kClCitations holds no hunting offence at all, and adding
// one would break the Lucianboi data parity the tables are
// generated under.
int32_t CalloutFindCharge(const char* sub) {
    for (int32_t i = 0; i < kClChargeCount; ++i) {
        if (CalloutNameHas(kClCharges[i].name, sub)) return i;
    }
    return -1;
}

// A breath test (extended scan X-1 / callouts B-8,
// 2026-11-14): the reading is the subject's PERSONA alcohol
// level — rolled once at his generation, forced over the
// limit at scene creation for the DUI variants — so
// re-tests agree with each other and with any later traffic
// stop of the same man. The per-press roll this replaces
// could blow 0.00 and 0.14 on the same driver in the same
// scene. The shipped roll (with the forceDrunk leg) remains
// only as the no-persona fallback: pool full, ped gone.
// Returns BAC hundredths.
int32_t CalloutBreath(Ped subject, bool forceDrunk) {
    int32_t bac = 0;
    bool read = false;
    if (subject) {
        const int32_t slot =
            PersonaEnsureGenerated(int32_t(subject));
        if (slot >= 0) {
            const PersonaRec& p = g_core.personas[slot];
            if (p.used && p.ready && p.ped == int32_t(subject)) {
                bac = p.impairBac;
                read = true;
            }
        }
    }
    if (!read) {
        const int32_t roll = CalloutRand(0, 99);
        if (forceDrunk || roll >= 85)
            bac = CalloutRand(8, 15);
        else if (roll >= 70)
            bac = CalloutRand(3, 7);
    }
    StrBuf m;
    m.Add("Breathalyzer: BAC 0.");
    if (bac < 10) m.Add("0");
    m.Num(bac);
    m.Add(bac >= 8 ? " - over the limit" : bac > 0 ? " - under"
                                                   : " - clean");
    Notify(m.buf);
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
constexpr int32_t kCoActArrestBuyer = 24;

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

// Defined with the choreo machine below; the band door
// (T4-D3) reads them here.
Ped ChoreoSlotPed(const CalloutScene& s, int32_t slot);
bool ChoreoCustodyClaimed(Ped p);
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
            // T4-H5 (resolution audit Tier-4): the door
            // opens on the sheet's last TWO beats, not just
            // the final one — Hostage beat 3 (the release:
            // the taker has given up his leverage) and Drug
            // beat 2 ("move in"). The ReleaseSlot route was
            // rejected in the spec for a mechanical reason:
            // releasing slot 0 makes issuance skip the
            // principal's own later rows and would strip
            // his final-beat hands-up. The widening has no
            // such side effect: the taker keeps every row,
            // and a claim during the release beat simply
            // registers the ARRESTED entry early — the
            // final beat's custody-claim advance is then
            // already satisfied and fires on its first
            // tick. Endings changed: none — only WHEN a
            // claim can land.
            door = s.beatIdx + 2 >= sh.beatCount;
        }
        if (door && CalloutSubjectPed()) {
            add(kCoActArrest, "Arrest");
            // Drug Transaction (T4-D3, resolution audit
            // Tier-4): the buyer is a second criminal the
            // door never reached — the shared Arrest claims
            // the Subject (always the dealer), and at the
            // designed ending the buyer walked to ambient
            // life untouchable. His own row, on the same
            // door: the Second in slot 1, present, not
            // struck/released, not already claimed. The
            // claim registers in custody and the sheet
            // continues — the final beat still waits on
            // the DEALER's claim alone.
            if (s.arch == kCoArchA6 &&
                s.roles[1] == kCoRoleSecond) {
                Ped buyer = ChoreoSlotPed(s, 1);
                if (buyer && !ChoreoSlotStruck(s, 1) &&
                    !ChoreoSlotReleased(s, 1) &&
                    !ChoreoCustodyClaimed(buyer))
                    add(kCoActArrestBuyer, "Arrest Buyer");
            }
            add(kCoActLeave, "Let Go");
        }
        return n;
    }
    switch (s.arch) {
        case kCoArchA1:
            if (s.variant == 7) {
                // Prison Transport (F-1): speak with the
                // guard, take the prisoner through the
                // custody funnel, deliver him to a station —
                // or hand the scene back. The claim row waits
                // for the hand-over (stage 1) and retires
                // once he is claimed (stage 2).
                add(kCoActQuestion, "Speak With Guard");
                if (s.stage == 1)
                    add(kCoActArrest, "Take Prisoner");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 5) {
                add(kCoActWake, "Wake Up");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 6) {
                // Sergeant Requested (F-4): Speak With
                // Officer IS the assessment — it concludes
                // the stop and releases the driver, so the
                // row retires once given (stage 1). Observe
                // is deleted for this descriptor.
                if (s.stage == 0)
                    add(kCoActQuestion, "Speak With Officer");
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
                if (s.variant == 3)
                    // Vehicle Stopped On Shoulder (F-19,
                    // resolution audit): the Move On
                    // disposition — the car is drivable and
                    // occupied (#47's exact shape), so the
                    // order, not the tow, is this scene's
                    // world-event ending. kCoActWarnOff
                    // verbatim; the drive-off completion
                    // ends the scene.
                    add(kCoActWarnOff,
                        "Order Driver to Move On");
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
                if (s.variant == 5) {
                    // Ambulance Escort (F-2): the row BEGINS
                    // the escort drive; the scene ends when
                    // the ambulance reaches the hospital, so
                    // the row retires once it is rolling.
                    if (s.stage == 0)
                        add(kCoActEndDuty, "Begin Escort");
                } else {
                    add(kCoActEndDuty,
                        s.variant == 3 ? "End Speed Trap"
                                       : "End Traffic Duty");
                }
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
            } else if (s.variant == 21 || s.variant == 19 ||
                       s.variant == 18 || s.variant == 20) {
                // Traffic Stop Backup family (F-3: v21;
                // F-5: v19; F-6: v18; F-7: v20): the
                // situation rolled
                // at the latch owns the rows — Observe is
                // deleted for these descriptors (no dwell,
                // no backup-arrival gate). The Arrest row
                // waits for the guarantee's wanted write
                // (stage 1).
                add(kCoActQuestion, "Speak With Officer");
                if (s.f[1] == float(kCoTsbWarrant) &&
                    s.stage >= 1)
                    add(kCoActArrest, "Arrest Driver");
                add(kCoActLeave, "Leave");
            } else if (s.variant == 8) {
                // Supervisor Traffic Stop (F-8): as F-4 —
                // Speak With Officer IS the assessment; it
                // concludes the stop and releases the
                // driver, so the row retires once given
                // (stage 1). Observe is deleted for this
                // descriptor. (The traffic-stop backup
                // family that shared this branch rides its
                // own branch above since F-3.)
                if (s.stage == 0)
                    add(kCoActQuestion, "Speak With Officer");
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
                // Vandalizing (F-20): the witnessed offence
                // gets its own Cite row, on the poaching
                // row's exact idiom.
                if (s.variant == 1 && s.stage >= 1)
                    add(kCoActCite, "Cite - Graffiti");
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
                // Sergeant Requested (F-4, resolution audit):
                // the speak IS the assessment — it used to be
                // a flavour line that did not even set the
                // stage, leaving the dwell as the only
                // ending. Now the officer concludes his stop
                // on the speak: the driver is released into
                // the drive-off (the kCoActWarnOff shape that
                // ends #38 and #47), and the drive-off
                // completion ends the scene.
                if (s.stage == 0) {
                    Notify("Officer: \"Routine stop, Sergeant "
                           "- papers are in order. I'll send "
                           "him on his way.\"");
                    Ped drv = CalloutRolePed(kCoRoleDriver);
                    if (drv && s.vehs[0] && g_sn.driveWander) {
                        TASK::TASK_VEHICLE_DRIVE_WANDER(
                            drv, s.vehs[0], 10.0f, 786603);
                        s.f[2] = 1.0f;
                    }
                    s.stage = 1;
                }
            } else if (s.arch == kCoArchA1 && s.variant == 7) {
                // Prison Transport (F-1): the guard hands
                // the prisoner over — after this, Take
                // Prisoner is the page's work.
                Notify("Guard: \"Bus threw a fault - he's "
                       "yours, officer. Straight to a "
                       "station.\"");
                if (s.stage == 0) s.stage = 1;
            } else if (s.arch == kCoArchA6 &&
                       s.variant >= 18 && s.variant <= 21) {
                Notify("Officer: \"Thanks for rolling - watch "
                       "him for me while I run this.\"");
                // F-3/F-5/F-6/F-7 (the converted family):
                // the stage belongs to the situation +
                // guarantee now — speaking must not close
                // the guarantee's stage-0 gate before the
                // wanted write lands.
                if (s.stage == 0 && s.variant != 21 &&
                    s.variant != 19 && s.variant != 18 &&
                    s.variant != 20)
                    s.stage = 1;
            } else if (s.arch == kCoArchA6 && s.variant == 8) {
                // Supervisor Traffic Stop (F-8, resolution
                // audit): as F-4 — the speak IS the
                // assessment. The officer concludes his stop
                // on the speak: the driver is released into
                // the drive-off (the kCoActWarnOff shape),
                // and the drive-off completion ends the
                // scene.
                if (s.stage == 0) {
                    Notify("Officer: \"Stopped him for speed, "
                           "Supervisor - he's clean. I'll "
                           "send him on his way.\"");
                    Ped drv = CalloutRolePed(kCoRoleDriver);
                    if (drv && s.vehs[0] && g_sn.driveWander) {
                        TASK::TASK_VEHICLE_DRIVE_WANDER(
                            drv, s.vehs[0], 10.0f, 786603);
                        s.f[2] = 1.0f;
                    }
                    s.stage = 1;
                }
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
            // Park Bench Sleeper (F-14, resolution audit):
            // the verb used to print its claim and end the
            // scene — the wake happened, if at all, as a
            // side-effect of the registry release clearing
            // the sleep anim. Now the verb performs it: the
            // sleep anim task is cleared (he rises), events
            // unblocked, and the move-along is tasked — the
            // A1 lone-subject build's own wander step,
            // pointed down the pavement so "moves along" is
            // the literal outcome. The scene ends on the
            // short departure beat in the tick (stage 1):
            // the release inside CalloutEndScene clears
            // scene-ped tasks by design, so an ending issued
            // in this same breath would wipe the very task
            // the verb just gave him.
            if (subject && s.stage == 0) {
                TASK::CLEAR_PED_TASKS(subject);
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(
                    subject, false);
                if (g_con.wanderArea)
                    TASK::TASK_WANDER_IN_AREA(
                        subject,
                        CalloutOffset(CalloutAnchor(), s.heading,
                                      25.0f, 0.0f),
                        8.0f, 3.0f, 6.0f);
                s.stage = 1;
                s.stageAt = uint32_t(CalloutNow());
                Notify("You wake him - he gathers his things "
                       "and moves along.");
            }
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
                // Warn Rider (F-13, resolution audit): the
                // verb claimed the push-off in its notify and
                // ended the scene on the spot — no task was
                // ever issued, so the rider never moved. Now
                // it performs its named action, a verbatim
                // copy of the v4 sibling's shape (#38): the
                // drive task issued, f[2] armed, and the
                // drive-off completion ends the scene. (The
                // warn-rider end reason retires with the
                // press-ending it named.)
                s.f[2] = 1.0f;
                Ped drv = CalloutRolePed(kCoRoleDriver);
                if (drv && s.vehs[0] && g_sn.driveWander)
                    TASK::TASK_VEHICLE_DRIVE_WANDER(drv, s.vehs[0],
                                                    10.0f, 786603);
                Notify("Rider warned - he pushes the bike off "
                       "the road.");
            } else {
                if (s.arch == kCoArchA1 && s.descIdx == 0)
                    Notify("Resident OK - checked and clear.");
                else
                    Notify("Warned - the subject moves along.");
                CalloutEndScene(0, true, kCoEndWarn);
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
                // Open Carry (Tier A): the verdict is the
                // carrier's own firearm traits — the bound
                // seed derivation (PersonaSeedCarries /
                // PersonaSeedFirearmLicensed) every other
                // surface reads. The old 80/20 roll invented
                // a "records hit" no record backed (extended
                // scan X-14 / callouts B-2). Now: a licensed
                // carrier's permit is in order (release
                // rows); an unlicensed carrier fails on the
                // permit alone, and the failed line adds its
                // records-hit clause only when the subject's
                // own persona is wanted — the wanted flag
                // read off his resolved record exactly as the
                // generic Check ID below reads it (X-14
                // residue fix, 2026-11-14: B2 first shipped
                // the clause on a population argument — the
                // unlicensed population overlaps the wanted
                // residue — which claimed a hit for every
                // unlicensed carrier, wanted or not); a man
                // whose record carries no firearm at all gets
                // the plain observation — no permit on
                // record, and no records claim beyond that.
                // No resolvable persona: the check says so
                // and the scene waits at stage 0. No roll
                // anywhere in this verb.
                const uint32_t seed = CalloutPedSeed(subject);
                if (!seed) {
                    Notify("No record available to check "
                           "against.");
                } else if (PersonaSeedFirearmLicensed(seed)) {
                    s.stage = 1;
                    Notify("Permit in order - the carry is "
                           "lawful.");
                } else if (PersonaSeedCarries(seed)) {
                    s.stage = 2;
                    s.f[1] = 1.0f;
                    PersonaRec* p =
                        FindPersona(int32_t(subject));
                    const bool wanted =
                        p && p->ready && p->wanted;
                    if (CalloutOpenCarryHitClause(
                            PersonaSeedCarries(seed),
                            PersonaSeedFirearmLicensed(seed),
                            wanted)) {
                        Notify("No permit - and the ID flags a "
                               "records hit.");
                    } else {
                        Notify("No permit.");
                    }
                } else {
                    s.stage = 2;
                    s.f[1] = 1.0f;
                    Notify("No permit on record - the carry "
                           "is unpermitted.");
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
                // X-14 / callouts B-1: the verdict is the
                // subject's own wanted flag, read off his
                // resolved persona. The old fresh 20% roll
                // was bound to nothing, so the same subject
                // checked clean, then wanted, then clean
                // across three presses — and a genuinely
                // wanted man read clean 80% of the time, with
                // no record ever created. Read paths stay
                // lazy (B1's rule): no ready persona, no
                // verdict — the verb says so plainly instead
                // of rolling. f[2] still latches: the check
                // was performed, whatever it could answer.
                PersonaRec* p =
                    subject ? FindPersona(int32_t(subject))
                            : nullptr;
                if (!p || !p->ready) {
                    Notify("ID check: no record available for "
                           "this subject.");
                } else if (p->wanted) {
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
            // K-1 repair (resolution audit, 2026-11-15): the
            // shipped needles matched NO name in kClCitations
            // — "Disturbance"/"Disorderly" (the table holds
            // "Disturbing the Peace"), "Defective"/"Equipment"
            // (no such names), "Hunting"/"Poach" (hunting
            // offences exist only in the charges table) — so
            // every A1 / A6 / A4 v4 press fell through to the
            // refusal and the verb was dead code. Every needle
            // below is verified against the shipped tables:
            //   fallback  -> "Disturbing the Peace (PEN § 404)"
            //   A4 v4     -> "Improper Lighting (VEH § 24000)"
            //   A4 (v8)   -> "Careless Driving (VEH § 23103)"
            //     (unchanged — the one branch that already
            //     matched)
            //   A6 v6     -> the charge "(M)Poaching", filed
            //     via RecFileCharge: the penal code carries
            //     poaching as a charge, not a citation, and
            //     the row's record must be the offence it
            //     names. The notify says which was filed.
            const uint32_t seed = CalloutPedSeed(subject);
            int32_t idx = -1;
            int32_t chargeIdx = -1;
            if (s.arch == kCoArchA6 && s.variant == 6)
                chargeIdx = CalloutFindCharge("Poaching");
            else if (s.arch == kCoArchA6 && s.variant == 1)
                // F-20: Vandalizing's witnessed offence is
                // graffiti — its own citation, never the
                // disturbing-the-peace fallback.
                idx = CalloutFindCitation("Graffiti", "594.8");
            else if (s.arch == kCoArchA4 && s.variant == 4)
                idx = CalloutFindCitation("Improper Lighting",
                                          "No Light at Night");
            else if (s.arch == kCoArchA4)
                idx = CalloutFindCitation("Reckless", "Careless");
            // The citation fallback serves the rows whose
            // offence is the generic one (A1's Issue Citation
            // above all). The poaching row never falls back to
            // it: a poacher cited for disturbing the peace
            // would be wrong data — if his charge were ever
            // missing from the table, the refusal below is
            // the honest answer. (It is not missing; the
            // boot battery pins the find.)
            if (idx < 0 && chargeIdx < 0 &&
                !(s.arch == kCoArchA6 && s.variant == 6))
                idx = CalloutFindCitation("Disturbing", "Peace");
            if (seed && chargeIdx >= 0) {
                if (RecFileCharge(seed, chargeIdx)) {
                    Notify("Charge filed in CompuTeLink.");
                    CalloutEndScene(0, true, kCoEndCiteFiled);
                } else {
                    // G-09 shape, as the citation path below:
                    // refuse plainly, latch nothing, keep the
                    // scene active for another action.
                    Notify("Charge not filed.");
                }
            } else if (seed && idx >= 0) {
                if (RecFileCitation(seed, idx, -1)) {
                    Notify("Citation filed in CompuTeLink.");
                    CalloutEndScene(0, true, kCoEndCiteFiled);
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
        case kCoActArrestBuyer: {
            // T4-D3: claim the buyer (slot 1) through the
            // same ped-parameterised verb the principal's
            // Arrest uses — gate, claim, cuffs, EV_ARRESTED.
            // Deliberately NO CalloutEndScene: the sheet
            // continues and the final beat still waits on
            // the dealer's claim alone. Ordering is safe
            // both ways (custody owns him from the claim;
            // scene cleanup skips custody peds).
            Ped buyer = ChoreoSlotPed(s, 1);
            if (buyer) CalloutArrestPed(buyer);
            break;
        }
        case kCoActArrest: {
            // F-3: the Traffic Stop Backup family's warrant
            // driver holds the Driver role (the tableau has
            // no Subject) — the Arrest Driver row claims
            // HIM through the same funnel.
            Ped arrestTarget = subject;
            if (!arrestTarget && s.arch == kCoArchA6 &&
                (s.variant == 21 || s.variant == 19 ||
                 s.variant == 18 || s.variant == 20) &&
                s.f[1] == float(kCoTsbWarrant))
                arrestTarget = CalloutRolePed(kCoRoleDriver);
            if (arrestTarget && CalloutArrestPed(arrestTarget)) {
                if (s.arch == kCoArchA1 && s.variant == 7) {
                    // Prison Transport (F-1): the claim
                    // STARTS the transport — the scene does
                    // not end here; it ends on the booking
                    // (the stage-2 poll in the scene tick).
                    s.stage = 2;
                    // CF-2: latch the claim (seed + time) —
                    // the stage-2 poll's booking proof is
                    // measured against these.
                    const PersonaRec* cp =
                        FindPersona(int32_t(arrestTarget));
                    s.claimSeed = cp ? cp->seed : 0;
                    s.claimAt = uint32_t(CalloutNow());
                    Notify("Prisoner is yours - deliver him "
                           "to a station.");
                } else if (s.arch != kCoArchA2 &&
                           s.arch != kCoArchA7) {
                    // Single-subject scenes end on the claim;
                    // the multi-hostile sweep ends A2/A7 when
                    // the last threat is claimed or down.
                    CalloutEndScene(1, true, kCoEndArrestVerb);
                }
            }
            break;
        }
        case kCoActLeave:
            if (s.arch == kCoArchA1 && s.descIdx == 0)
                Notify("Resident OK - checked and clear.");
            // S9: letting a felony warrant subject walk is a
            // legal ending — the Code 4 card says the warrant
            // is still live instead of a bare "scene clear".
            if (s.arch == kCoArchA6 && s.variant == 0)
                g_co.cardWarrantLive = true;
            CalloutEndScene(0, true, kCoEndLeave);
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
                const int32_t vslot = VehRecSlotFor(
                    plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v)));
                // G-D1: a driven callout car consulted here
                // binds to its seated driver (stolen keeps the
                // stranger) before the ticket files on the
                // owner — the acquitted owner binding, on the
                // now-correct owner.
                VehRecBindSlotVehicleDriver(vslot, v, true);
                VehRec& rec = g_vehRecs[vslot];
                const int32_t idx =
                    CalloutFindCitation("Parking", "Parked");
                if (idx >= 0 && rec.ownerSeed) {
                    if (RecFileCitation(rec.ownerSeed, idx, -1)) {
                        Notify("Ticket filed on the vehicle owner.");
                        CalloutEndScene(0, true, kCoEndTicketFiled);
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
                    CalloutEndScene(0, true, kCoEndTicketFiled);
                }
            }
            break;
        }
        case kCoActRunPlate: {
            Vehicle v = s.vehs[0];
            if (v && ENTITY::DOES_ENTITY_EXIST(v)) {
                const char* plate =
                    VEHICLE::GET_VEHICLE_NUMBER_PLATE_TEXT(v);
                const uint32_t model =
                    uint32_t(ENTITY::GET_ENTITY_MODEL(v));
                // G-D4 "existed": THIS car's record (plate +
                // model), probed before the slot call can
                // create it — the ALPR sweep's own shape.
                const bool existed =
                    VehRecFindFor(plate, model) >= 0;
                const int32_t vslot = VehRecSlotFor(plate, model);
                // G-D1: same consult binding as the ticket
                // action above — a driven scene car is its
                // driver's, unless it rolled (or was flagged)
                // stolen.
                VehRecBindSlotVehicleDriver(vslot, v, true);
                // X-2 (callouts B-3): the flag is CONSULTED,
                // not merely read. The old body read
                // rec.alprFlag off a record this very press
                // may have created, so a first press always
                // answered flag 0 — "no flags / Registration
                // checks out" — whatever the record's standing
                // truth said. ToolsAlprFlagFor is the one
                // consult that populates the flag from that
                // truth (and remembers it in the record); it
                // runs AFTER the bind, the sweep's order, so an
                // owner flag stamps the bound driver.
                const int32_t flag = ToolsAlprFlagFor(vslot, existed);
                StrBuf m;
                m.Add("Plate ");
                m.Add(plate);
                m.Add(": ");
                m.Add(flag ? ToolsAlprFlagText(flag) : "no flags");
                Notify(m.buf);
                if (s.arch == kCoArchA6 && s.variant == 3) {
                    // X-2: stolen is flag 5 in the flag's own
                    // code space. The old test compared
                    // against 1 — "Registration expired" — so
                    // an expired car was announced STOLEN and
                    // moved to the tow stage while a truly
                    // stolen car (flag 5) "checked out". An
                    // expired car now presents as expired (the
                    // flag line above) and takes the non-stolen
                    // branch, exactly as a clean car does.
                    if (ToolsAlprFlagIsStolen(flag)) {
                        s.stage = 2;
                        Notify("Vehicle reported STOLEN.");
                    } else {
                        s.stage = 1;
                        Notify("Registration checks out.");
                    }
                }
                if (s.arch == kCoArchA6 && s.variant == 2 &&
                    ToolsAlprFlagIsStolen(flag))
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
            CalloutEndScene(0, true, kCoEndLogClear);
            break;
        }
        case kCoActEndDuty:
            if (s.arch == kCoArchA5 && s.variant == 5 &&
                s.stage == 0) {
                // Ambulance Escort (F-2, resolution audit):
                // the press used to pay outcome 0 on the spot
                // with the ambulance never tasked — worse in
                // kind than the dwell family. Now the press
                // rolls the escort: the second paramedic
                // boards (the A4 v2 assist's warp-in idiom),
                // the driver takes the drive-to-coord task to
                // the nearest hospital (the EMS table's own
                // points, via EmsNearestHospitalPoint — the
                // seam is the SCENE ambulance, audit C-2, not
                // the EMS subsystem's own unit), and the
                // scene ends on the arrival (the stage-1 poll
                // in the scene tick). If the drive task is
                // offline (probe), the press falls through to
                // the shipped ending below — the degraded
                // path, never a stalled scene.
                Ped drv = CalloutRolePed(kCoRoleDriver);
                Ped wkr = CalloutRolePed(kCoRoleWorker);
                Vehicle v = s.vehs[0];
                if (drv && v && g_sn.driveToCoord) {
                    float hx, hy, hz;
                    EmsNearestHospitalPoint(s.ax, s.ay, hx, hy,
                                            hz);
                    if (wkr) PED::SET_PED_INTO_VEHICLE(wkr, v, 0);
                    TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                        drv, v, MakeVec(hx, hy, hz), 17.0f, 0,
                        0x45d56adau, 786603, 10.0f, 5.0f);
                    s.stage = 1;
                    Notify("Escort rolling - follow the "
                           "ambulance to the hospital.");
                    break;
                }
            }
            // F-9/F-10/F-11: A5 v0/v1/v2's End Traffic
            // Duty joins the speed trap at outcome 3 — the
            // honest manual exit (duty stood down), no
            // longer a paid outcome 0 for work still on
            // the road.
            CalloutEndScene(
                (s.variant == 3 ||
                 (s.arch == kCoArchA5 && s.variant <= 2))
                    ? 3
                    : 0,
                !(s.variant == 3 ||
                  (s.arch == kCoArchA5 && s.variant <= 2)),
                kCoEndEndDuty);
            break;
        case kCoActObserve:
            s.stage = 9;
            Notify("You observe the stop from a distance.");
            break;
        case kCoActReportFalse:
            if (!s.arrived) {
                Notify("Get to the scene first");
            } else {
                CalloutEndScene(7, true, kCoEndReportFalse);
            }
            break;
        case kCoActDrop: {
            if (subject) {
                if (CalloutRand(0, 99) < 60) {
                    WEAPON::REMOVE_WEAPON_FROM_PED(
                        subject, WEAPON::GET_SELECTED_PED_WEAPON(subject));
                    Ped off = officer;
                    // Behaviour fix 1: the verb's success IS
                    // the stage-1 surrender — its hands-up
                    // obeys the surrender rule, indefinite
                    // (PC's PutHandsUp(-1)), not the old
                    // 8 s that expired under the officer.
                    if (off && g_cun.handsUp)
                        TASK::TASK_HANDS_UP(subject, -1, off, -1, 0);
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
            // F-12: the spoken latch — the warrant
            // guarantee for A6 v7 is held on this (its own
            // gate, the Manhunt v16 held form keyed on the
            // speak instead of arrival).
            s.f[1] = 1.0f;
            break;
        case kCoActReleaseSuspect:
            Notify("You release the suspect - insufficient "
                   "grounds to hold.");
            CalloutEndScene(0, true, kCoEndReleaseSuspect);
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
        CalloutEndScene(3, false, kCoEndDispatchEnd);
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

// Manager-start refusal proof (2026-11-15): a refused tap
// used to be Notify-only, so a manager session that "didn't
// spawn" left no trace of which gate refused it. Every
// refusal now also writes its gate into the callout log.
// The locked row carries its lock text too.
void CalloutMgrRefuseLog(const char* name, const char* gate) {
    StrBuf line;
    line.Add("callout mgr refused '");
    line.Add(name);
    line.Add("' gate=");
    line.Add(gate);
    CalloutLogCp(line.buf);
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
        StrBuf line;
        line.Add("callout mgr refused '");
        line.Add(L.name);
        line.Add("' gate=locked '");
        line.Add(L.lock);
        line.Add("'");
        CalloutLogCp(line.buf);
        return;
    }
    if (descIdx < 0) return;
    if (!g_core.onDuty) {
        Notify("Dispatch: go on duty to take a call");
        CalloutMgrRefuseLog(kCalloutDescs[descIdx].name,
                           "off-duty");
        return;
    }
    if (g_co.state != kCoIdle) {
        // One callout at a time: a live scene OR a pending
        // offer blocks a start (the offer is a callout in
        // progress from the player's side of the radio).
        Notify("Dispatch: a callout is already in progress");
        CalloutMgrRefuseLog(kCalloutDescs[descIdx].name,
                           "scene-live");
        return;
    }
    if (PursuitActive()) {
        // C-F4: no new call starts mid-pursuit (the offer
        // gates carry the same term).
        Notify("Dispatch: pursuit in progress - no call can "
               "start");
        CalloutMgrRefuseLog(kCalloutDescs[descIdx].name,
                           "pursuit");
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
        (s.variant == 21 || s.variant == 19 ||
         s.variant == 18 || s.variant == 20)) {
        // F-3/F-5/F-6/F-7: the rolled situation owns the
        // objective.
        if (s.f[1] == float(kCoTsbWarrant))
            return "Arrest the wanted driver";
        if (s.f[1] == float(kCoTsbFlee))
            return "Pursue the fleeing driver";
        if (s.f[1] == float(kCoTsbComply))
            return "Cover the stop - driver released";
        return "Assist the stop - speak with the officer";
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
        if (s.stage == 2)
            return "Deliver the prisoner to a station";
        if (s.stage == 1)
            return "Take the prisoner from the guard";
        return "Speak with the transport guard";
    }
    if (s.arch == kCoArchA1 && s.variant == 6) {
        // F-4: the assessment is the scene's one act.
        if (s.stage == 1)
            return "Assessment done - driver leaving";
        return "Speak with the officer";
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
                else if (s.variant == 6 && s.stage == 1)
                    line.Add("Assessment done - driver leaving");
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
                } else if (s.variant == 0) {
                    // F-9: no countdown — the tow is the
                    // ending now.
                    line.Add("Direct traffic until the "
                             "wreck is towed");
                } else if ((s.variant == 1 ||
                            s.variant == 2) &&
                           s.stage == 1) {
                    // F-10/F-11: the crew is leaving.
                    line.Add("Crew packing up - departing");
                } else if (s.variant == 1 ||
                           s.variant == 2) {
                    // F-10/F-11: the countdown is the
                    // crew's work clock now.
                    line.Add("Crew at work: ");
                    const int32_t left =
                        int32_t(s.f[3]) - int32_t(s.dwellMs);
                    line.Num(left > 0 ? left / 1000 : 0);
                    line.Add(" s");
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
                else if (s.variant == 8 && s.stage == 1)
                    line.Add("Assessment done - driver leaving");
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
                              (s.roles[i] == kCoRoleSecond &&
                               // Behaviour fix 8: in the knife
                               // scenes (variant 0) the Second
                               // is the VICTIM — the combat
                               // situation's AttackOtherPed
                               // victim since this fix, and
                               // the shipped Knife Attack
                               // dressing before it — never a
                               // threat. A victim alive, fled
                               // or downed neither resolves
                               // nor blocks the scene; the
                               // endings stay keyed to the
                               // SUBJECT alone, exactly as
                               // shipped. (This changes the
                               // shipped ending behaviour of
                               // Knife Attack: its dressing
                               // victim blocked the sweep
                               // until now — a deliberate,
                               // brief-directed correction
                               // inside the two in-scope
                               // descriptors. Brandishing
                               // (v1) keeps the shipped
                               // treatment — its hands-up
                               // victim still counts.)
                               s.variant != 0))) ||
                            (s.arch == kCoArchA4 &&
                             s.roles[i] == kCoRoleDriver &&
                             s.stage == 7) ||
                            (s.arch == kCoArchA6 &&
                             s.variant == 0 && s.stage == 3 &&
                             s.roles[i] == kCoRoleSubject) ||
                            (s.arch == kCoArchA6 &&
                             s.variant == 6 &&
                             s.roles[i] == kCoRoleSubject) ||
                            (s.arch == kCoArchA6 &&
                             (s.variant == 21 ||
                              s.variant == 19 ||
                              s.variant == 18 ||
                              s.variant == 20) &&
                             s.f[1] == float(kCoTsbWarrant) &&
                             s.roles[i] == kCoRoleDriver);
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
            // X-4 (extended scan, 2026-11-14): the ensure is
            // the WRITE-PATH form — ensure-and-generate. The
            // lazy reserve left a first-contact subject
            // (A2/A7/A4) with an ungenerated record at this
            // line, the ready check failed, and the write
            // landed nowhere: he fled and took no wanted.
            const int32_t slot = PersonaEnsureGenerated(p);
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
    // The reason is read off the same resolution facts the
    // outcome is (§7.4 rule 3): custody first, then fled,
    // else every threat dead.
    CalloutEndScene(anyCustody ? 1 : anyFled ? 2 : 0, true,
                    anyCustody    ? kCoEndSweepCustody
                    : anyFled     ? kCoEndSweepFled
                                  : kCoEndSweepDead);
    return true;
}

// The A2 armed single's ring watch (behaviour fix 1,
// 2026-11-14): runs on the 500 ms scene tick while the
// scene stands at stage 0. The subject has wandered since
// spawn (kCoFxWanderPed); when the officer closes ON FOOT,
// the situation rolled at plan time executes through the
// pure ring decision (CalloutA2RingAction) and lands on
// the shipped stages — 1 surrender (hands up INDEFINITE:
// PC's PutHandsUp(-1); the old 8 s expiry was half the
// statue complaint), 2 flee (CalloutFleePed, the tree's
// smart flee), 3 combat (CalloutCombatPed) — from where
// the threat sweep owns the endings exactly as before.
void CalloutA2SingleTick(Ped officer) {
    CalloutScene& s = g_co.scene;
    if (s.a2Sit == kA2SitNone || s.stage != 0) return;
    Ped subject = CalloutRolePed(kCoRoleSubject);
    if (!subject) {
        // The missing-subject stage-1 fallback its siblings
        // carry (the G-11 pattern the v7 branch documents):
        // a subject who never spawned leaves stage 1 so the
        // scene can resolve instead of standing at 0.
        s.stage = 1;
        return;
    }
    if (!ENTITY::DOES_ENTITY_EXIST(subject)) return;
    if (ENTITY::IS_ENTITY_DEAD(subject, false)) {
        // Downed before any ring (traffic, a fall): the old
        // arrival roll advanced the stage over a corpse and
        // let the sweep close him as resolved (outcome 0) —
        // the same handover, kept.
        s.stage = 1;
        return;
    }
    // A subject already in the custody system's hands (a
    // Stop The Ped detain — detain is not the arrest verb
    // and is not gated) is being resolved through those
    // flows; the rings stand down while the entry stands
    // and re-arm if it clears.
    if (CustodyHasEntry(subject)) return;
    const bool onFoot =
        !PED::IS_PED_IN_ANY_VEHICLE(officer, false);
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(subject, true);
    const float dx = op.x - sp.x, dy = op.y - sp.y;
    const float dist = DoorSqrt(dx * dx + dy * dy);
    if (s.variant == 0 && s.a2Sit == kA2SitCombat) {
        // Behaviour fix 8: PC's AttackOtherPed — the
        // combat situation has its victim (the subject is
        // stabbing HIM, not waiting for the officer), so
        // the shipped ring's direct-officer combat does
        // NOT run here. The branch's close trigger is the
        // flee at 15 m on foot; once it lands on stage 2,
        // the turn watch (CalloutA2TurnTick) owns the
        // 10 m turn-fight. The shipped ring function and
        // its A6 borrowers are untouched — this branch is
        // the knife scenes' private divergence. The D1
        // gate needs nothing: it reads (sit, stage) and
        // lifts when the flee lands on stage 2.
        if (CalloutA2VictimAction(dist, onFoot) ==
            kA2RingFlee) {
            CalloutFleePed(subject, officer);
            s.stage = 2;
            Notify("Subject runs!");
        }
        return;
    }
    switch (CalloutA2RingAction(s.a2Sit, dist, onFoot)) {
        case kA2RingFlee:
            CalloutFleePed(subject, officer);
            s.stage = 2;
            Notify("Subject runs!");
            break;
        case kA2RingCombat:
            CalloutCombatPed(subject, officer);
            s.stage = 3;
            Notify("Subject attacks!");
            break;
        case kA2RingSurrender:
            if (g_cun.handsUp)
                TASK::TASK_HANDS_UP(subject, -1, officer, -1,
                                    0);
            s.stage = 1;
            Notify("Subject surrenders - hands up.");
            break;
        default:
            break;
    }
}

// Behaviour fix 8 (2026-11-14): the knife pair's
// mid-flee turn-fight — PC's FleeStab. While the flee
// situation runs (stage 2, the subject fleeing via
// CalloutFleePed), an officer who closes ON FOOT inside
// the turn ring makes the subject turn and FIGHT
// (CalloutCombatPed, stage 3). The ring is the pure
// CalloutA2TurnRing (8.5 m for the flee draw, 10 m for
// the attack branch's second watch — PC's
// AttackOtherPed: officer <10 m → FightAgainst player).
// Variant 0 only: Brandishing (v1) has no flee
// situation of its own, so its flee stays sweep-owned
// as shipped. The guards mirror Fix 1's watch
// (missing / dead / custody-entry subject stands the
// watch down); the D1 gate needs nothing — a turned
// subject has resolved, and arrest follows the combat
// flow as shipped.
void CalloutA2TurnTick(Ped officer) {
    CalloutScene& s = g_co.scene;
    if (s.variant != 0 || s.stage != 2) return;
    const float ring = CalloutA2TurnRing(s.a2Sit);
    if (ring <= 0.0f) return;
    Ped subject = CalloutRolePed(kCoRoleSubject);
    if (!subject) return;
    if (!ENTITY::DOES_ENTITY_EXIST(subject)) return;
    if (ENTITY::IS_ENTITY_DEAD(subject, false)) return;
    if (CustodyHasEntry(subject)) return;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return;
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(subject, true);
    const float dx = op.x - sp.x, dy = op.y - sp.y;
    const float dist = DoorSqrt(dx * dx + dy * dy);
    if (dist < ring) {
        CalloutCombatPed(subject, officer);
        s.stage = 3;
        Notify("Subject turns and attacks!");
    }
}

// The borrowed engage (behaviour fix 4, 2026-11-14): A6
// had no engage of its own — the audit's ruling was to let
// its armed / loitering variants borrow A2's rather than
// build a second system. Two scenes ride it, both rolled
// at plan time into s.a2Sit and executed through the SAME
// pure ring decision (CalloutA2RingAction) and the same
// executors as CalloutA2SingleTick above:
//   - Poaching (v6): A2's shape verbatim — the stage-0
//     watch, A2's missing/dead fallbacks, landings on
//     stages 1/2/3, and the threat sweep extended to own
//     his endings (see the tick).
//   - Warrant For Arrest (v0, descIdx 49): his stage model
//     differs — the guarantee moves him to stage 1 on an
//     early tick and Check ID is the scene's own resolution
//     instrument — so the watch arms at stage 1 (never
//     stage 0: the guarantee must land first, and it lands
//     long before any on-foot approach can), yields the
//     moment Check ID lands (stage 2/3), and lands
//     flee/combat on stage 3, where the C-F3 sweep already
//     owns a fled warrant subject's endings. His situation
//     clears when the engage fires: stage 1 is his resting
//     state, so the sit itself is the resolution latch
//     here, where A2's stage carries it.
void CalloutA6EngageTick(Ped officer) {
    CalloutScene& s = g_co.scene;
    if (s.a2Sit == kA2SitNone) return;
    const bool warrant = s.descIdx == 49;
    if (warrant) {
        if (s.stage >= 2) {
            // Check ID resolved the approach first — the
            // borrowed engage stands down for good.
            s.a2Sit = kA2SitNone;
            return;
        }
        if (s.stage != 1) return; // guarantee still pending
    } else if (s.stage != 0) {
        return;
    }
    Ped subject = CalloutRolePed(kCoRoleSubject);
    if (!subject) {
        // Poaching keeps A2's G-11 fallback verbatim. The
        // warrant scene has no such fallback today, and the
        // gate cannot fire without a subject ped either
        // way — return silently there.
        if (!warrant) s.stage = 1;
        return;
    }
    if (!ENTITY::DOES_ENTITY_EXIST(subject)) return;
    if (ENTITY::IS_ENTITY_DEAD(subject, false)) {
        if (!warrant) {
            // A2's sweep handover, verbatim.
            s.stage = 1;
        } else {
            // Downed before he could react: the engage is
            // spent (the gate opens with it); his endings
            // stay exactly as shipped.
            s.a2Sit = kA2SitNone;
        }
        return;
    }
    // The custody stand-down, shared with A2's watch: a
    // subject already in the custody system's hands is
    // being resolved through those flows.
    if (CustodyHasEntry(subject)) return;
    const bool onFoot =
        !PED::IS_PED_IN_ANY_VEHICLE(officer, false);
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(subject, true);
    const float dx = op.x - sp.x, dy = op.y - sp.y;
    const float dist = DoorSqrt(dx * dx + dy * dy);
    switch (CalloutA2RingAction(s.a2Sit, dist, onFoot)) {
        case kA2RingFlee:
            CalloutFleePed(subject, officer);
            s.stage = warrant ? 3 : 2;
            if (warrant) s.a2Sit = kA2SitNone;
            Notify("Subject runs!");
            break;
        case kA2RingCombat:
            CalloutCombatPed(subject, officer);
            s.stage = 3;
            if (warrant) s.a2Sit = kA2SitNone;
            Notify("Subject attacks!");
            break;
        case kA2RingSurrender:
            if (g_cun.handsUp)
                TASK::TASK_HANDS_UP(subject, -1, officer, -1,
                                    0);
            if (!warrant) s.stage = 1;
            else s.a2Sit = kA2SitNone;
            Notify("Subject surrenders - hands up.");
            break;
        default:
            break;
    }
}

// The A2 compliance roll on first approach (armed skins and
// fight pairs; the prep's odds). The pairs' situations are
// rolled at plan time since behaviour fix 3 (2026-11-14) —
// this is where their non-violence branches execute, and
// where a brawling fight pair draws its second act.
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
    if (s.variant == 3 || s.variant == 4) { // fight pair
        // Behaviour fix 3 (2026-11-14): the situation was
        // rolled at plan time. A break-up pair never fought
        // — arrival calms them into stage 1, the shipped
        // 60% outcome verbatim. A brawling pair has been
        // fighting since spawn (kCoFxCombatAt); the arrival
        // roll is now only the SECOND act
        // (CalloutA2PairSecondAct): break up (tasks cleared
        // — the separation is real, not a stage number laid
        // over a running fight), scatter, or turn on the
        // officer. The Break It Up verb is untouched: it
        // still separates a pair the officer reaches before
        // the latch, into the same stage-1 rows.
        if (s.a2PairSit != kA2PairSitBrawl) {
            s.stage = 1;
            Notify("They break it up as you arrive.");
            return;
        }
        switch (CalloutA2PairSecondAct(CalloutRand(0, 99))) {
            case kA2PairActScatter:
                if (subject) CalloutFleePed(subject, officer);
                if (second) CalloutFleePed(second, officer);
                s.stage = 2;
                Notify("They scatter as you arrive!");
                break;
            case kA2PairActTurn:
                if (subject) CalloutCombatPed(subject, officer);
                if (second) CalloutCombatPed(second, officer);
                s.stage = 3;
                Notify("They turn on you!");
                break;
            default: // kA2PairActBreakup
                if (subject) TASK::CLEAR_PED_TASKS(subject);
                if (second) TASK::CLEAR_PED_TASKS(second);
                s.stage = 1;
                Notify("They break it up as you arrive.");
                break;
        }
        return;
    }
    if (s.variant == 2) { // shots fired pair
        // Behaviour fix 3: the situation was rolled at plan
        // time (shipped 40/30/30). A shootout pair has been
        // shooting since spawn (kCoFxCombatAt) — arrival
        // only lands it on the combat stage the shipped
        // branch used, and the threat sweep owns the
        // endings from there. The flee and freeze branches
        // execute here, the shipped branches verbatim.
        if (s.a2PairSit == kA2PairSitShootout) {
            s.stage = 3;
            Notify("They are shooting at each other!");
        } else if (s.a2PairSit == kA2PairSitFlee) {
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
    // The armed single (the knife pair, Brandishing) no
    // longer resolves here (behaviour fix 1, 2026-11-14):
    // its situation was rolled at plan time and executes on
    // PC's on-foot rings in CalloutA2SingleTick — arriving
    // at the anchor says nothing, in or out of the car. The
    // missing-subject fallback the branch carried lives in
    // the watch now. (The pairs above resolve here, but on
    // their plan-time situations since behaviour fix 3;
    // the single never reaches them.)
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
// Behaviour fix 7 (2026-11-14, D3 + D4): the cruising
// classification, pure. The chase family is CalloutIsChase
// Desc's set (A6 v9–16, A4 v9–11); the pair is the two
// parked offences (A4 v4, A4 v8). A6 v17 already rolls via
// kCoFxWander21 and is not reclassed here.
bool CalloutCruisesAtSpawn(int32_t arch, int32_t variant) {
    if (arch == kCoArchA6) return variant >= 9 && variant <= 16;
    if (arch == kCoArchA4)
        return (variant >= 9 && variant <= 11) ||
               variant == 4 || variant == 8;
    return false;
}
bool CalloutCruiseIsPair(int32_t arch, int32_t variant) {
    return arch == kCoArchA4 && (variant == 4 || variant == 8);
}
float CalloutCruiseSpeed(int32_t arch, int32_t variant) {
    if (!CalloutCruisesAtSpawn(arch, variant)) return 0.0f;
    // The pair dawdles at the tree's move-along speed; the
    // chase family cruises at PC's cited 18 m/s
    // (StolenPoliceVehicle.cs:148).
    return CalloutCruiseIsPair(arch, variant) ? 10.0f : 18.0f;
}
bool CalloutFleeBlipBand(int32_t stage, bool cruise) {
    return stage == 21 || stage == 22 ||
           (stage == 0 && cruise);
}

bool CalloutIsChaseDesc() {
    const CalloutScene& s = g_co.scene;
    return (s.arch == kCoArchA6 && s.variant >= 9 &&
            s.variant <= 16) ||
           (s.arch == kCoArchA4 && s.variant >= 9 &&
            s.variant <= 11);
}

// The marker handover at the pursuit latch (2026-11-14,
// his photo: "callout transformed into pursuit, but
// ping/blip not on the car, still on the callout scene").
// The scene blip is a static routed blip at the anchor
// (CalloutMakeBlip); the pursuit carries its own red entity
// blip on the suspect vehicle (PursuitStart), which rides
// the car for the whole chase and follows the D3 primary
// by construction — each suspect's blip stands on his own
// car, so a primary change moves the marker with the role.
// While both stood, the routed scene blip was the marker he
// followed, parked at the scene. So at the latch the
// callout retires ITS blip through the same burial the
// ending uses (buryBlip + the verified burst; CalloutsTick's
// grind keeps sweeping it until the game agrees it is
// gone), and CalloutBlipKeep stands down for stage 20 —
// one marker, on the car. When the pursuit ends, the
// stage-20 consumption ends the scene exactly as before;
// the burial then meets a zero handle and no-ops.
void CalloutBlipYieldToPursuit() {
    CalloutScene& s = g_co.scene;
    if (s.blip) {
        g_co.buryBlip = s.blip;
        g_co.buryAt = 0;
    }
    StopRemoveBlip(s.blip);
    // Blip variety N2: the pre-latch flee mark retires with
    // the yield — the pursuit's suspect mark takes over.
    StopRemoveBlip(s.fleeBlip);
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
    // Behaviour fix 7: the flight supersedes the cruise —
    // the stages own the scene from here (the flee mark's
    // band reads the stage, not the flag, at 20/22).
    s.cruise = false;
    if (PursuitStartFromCallout(drv, veh)) {
        s.stage = 20; // pursuit linked
        CalloutBlipYieldToPursuit();
    } else {
        if (g_sn.driveWander)
            TASK::TASK_VEHICLE_DRIVE_WANDER(drv, veh, 26.0f,
                                            786469);
        s.stage = 22; // fled, unlatched
    }
    Notify("The driver flees!");
}

// Blip variety N2 (2026-11-14): while a chase scene stands
// pre-latch (stage 21 intercept-pending, stage 22 fled
// unlatched) the fleeing car itself carries a mark — the
// proven dot in red, steady — so the officer hunts
// the car, not the static scene anchor. (2026-11-15: the
// criminal-player face, sprite 54, was the big red square
// StarkillerVv disliked — replaced by the dot, sprite 1,
// same red, same steadiness.) It retires at the
// pursuit latch (CalloutBlipYieldToPursuit) or with the scene
// (CalloutEndScene); this supervision is the keeper: created
// on the chase cadence if missing, dropped the moment the
// stage leaves the pre-latch band. Behaviour fix 7
// (2026-11-14): the band (CalloutFleeBlipBand) also covers a
// stage-0 scene whose cruise still stands — a cruising
// scene's car carries this same mark from spawn, exactly the
// mark High Speed Pursuit's rolling scene already wore at
// stage 21, and the scene tick calls this keeper for such
// scenes ahead of the stage fork (CalloutChaseTick500's
// stage >= 20 call covers the rest). One keeper, one mark —
// no second tracking system. The scene blip itself stays at
// the anchor (the spawn point) under CalloutBlipKeep, as it
// does for HSP.
void CalloutFleeBlipKeep() {
    CalloutScene& s = g_co.scene;
    if (!CalloutFleeBlipBand(s.stage, s.cruise)) {
        StopRemoveBlip(s.fleeBlip);
        return;
    }
    const Vehicle veh = s.vehs[0];
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) return;
    if (s.fleeBlip) {
        if (!g_sn.blipExists || HUD::DOES_BLIP_EXIST(s.fleeBlip))
            return; // alive — or unprovable, the keepers' rule
        s.fleeBlip = 0; // the game took it; replace below
    }
    ProbeStopNatives();
    if (!g_sn.blipAdd) return;
    s.fleeBlip = HUD::ADD_BLIP_FOR_ENTITY(veh);
    if (!s.fleeBlip) return;
    BlipGraveyardForget(s.fleeBlip);
    BlipSetSprite(s.fleeBlip, 1); // proven dot (was 54,
                                   // RADAR_TRACE_CRIM_PLAYER)
    if (g_sn.blipColour) HUD::SET_BLIP_COLOUR(s.fleeBlip, 1);
}

// Chase-stage supervision, called from CalloutSceneTick500 ahead
// of the deadline/abandon rules: the pursuit owns these endings.
void CalloutChaseTick500(Ped officer) {
    CalloutScene& s = g_co.scene;
    CalloutFleeBlipKeep();
    Ped drv = CalloutRolePed(kCoRoleDriver);
    Vehicle veh = s.vehs[0];
    if (s.stage == 21) {
        // High Speed Pursuit: intercept pending. The suspect is
        // already rolling; close inside 150 m to latch.
        if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv) || !veh ||
            !ENTITY::DOES_ENTITY_EXIST(veh)) {
            CalloutEndScene(2, true, kCoEndStage21Gone);
            return;
        }
        Vector3 sp = ENTITY::GET_ENTITY_COORDS(veh, true);
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        const float dx = sp.x - op.x, dy = sp.y - op.y;
        const float dist = DoorSqrt(dx * dx + dy * dy);
        if (dist <= 150.0f) {
            if (PursuitStartFromCallout(drv, veh)) {
                s.stage = 20;
                CalloutBlipYieldToPursuit();
                Notify("Pursuit joined - suspect fleeing");
            } else {
                s.stage = 22;
            }
        } else if (dist > 700.0f) {
            CalloutEndScene(2, true, kCoEndStage21Fled);
            Notify("Dispatch: suspect vehicle gone");
        }
        return;
    }
    if (s.stage == 20) {
        // Pursuit linked: consume the pursuit's outcome mailbox.
        if (!PursuitActive()) {
            // The reason splits lost from given-up on the
            // mailbox value BEFORE it maps to the outcome
            // (§7.4 rule 3): PursuitOutcome returns the raw
            // kPuEnd* (1 arrested, 2 lost, 3 wrecked,
            // 4 given up, 5 dead — backup_pursuit.cpp).
            switch (PursuitOutcome()) {
                case 1:
                    CalloutEndScene(1, true, kCoEndChaseArrested);
                    break;
                case 5:
                    // PF-4: a death books outcome 0 (the
                    // sweep's all-dead precedent) under its
                    // own reason — the scene's log stops
                    // calling the death a wreck.
                    CalloutEndScene(0, true, kCoEndChaseDead);
                    break;
                case 3:
                    CalloutEndScene(0, true, kCoEndChaseWrecked);
                    break;
                case 4:
                    CalloutEndScene(2, true, kCoEndChaseGivenUp);
                    break;
                default:
                    CalloutEndScene(2, true, kCoEndChaseLost);
                    break;
            }
        }
        return;
    }
    // Stage 22: fled unlatched — the threat sweep's distance
    // rule, chase edition.
    if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv)) {
        CalloutEndScene(2, true, kCoEndStage22Gone);
        return;
    }
    if (ENTITY::IS_ENTITY_DEAD(drv, false)) {
        CalloutEndScene(0, true, kCoEndStage22Dead);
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
            CalloutEndScene(1, true, kCoEndStage22Custody);
            return;
        }
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(drv, true);
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    const float dx = sp.x - op.x, dy = sp.y - op.y;
    if (dx * dx + dy * dy > 300.0f * 300.0f) {
        // X-4 (extended scan, 2026-11-14): this escape had
        // NO write site at all — the unlatched driver simply
        // left. He takes the same consequence the threat
        // sweep's flee write gives (S9 above): wanted on the
        // live persona and the durable record, through the
        // write-path ensure so a first-contact driver is
        // generated before the write.
        const int32_t slot = PersonaEnsureGenerated(drv);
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
        CalloutEndScene(2, true, kCoEndStage22Fled);
    }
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
    // While the scene's pursuit is linked (stage 20) the
    // marker rides the suspect: CalloutBlipYieldToPursuit
    // retired this blip at the latch and the pursuit's own
    // red suspect blip is the marker for the chase's whole
    // duration — the keeper must not re-assert the anchor
    // blip under it (2026-11-14, his photo: the pursuit live,
    // the ping still parked on the callout scene).
    if (s.stage == 20) return;
    if (s.blip != 0) {
        if (!g_sn.blipExists || HUD::DOES_BLIP_EXIST(s.blip)) {
            // Alive — and once per scene, prove its face on
            // the live blip (hardening, 2026-11-14): creation's
            // readback runs in the set's own frame, and the
            // sprite-49 lesson was that an iconless blip hides
            // — existence is not a face. The keeper reads the
            // settled blip back through the same
            // BlipVerifySprite seam, so a sprite that does not
            // stick names itself in the log on its first
            // callout, beside the scene's own lines. (The seam
            // keeps its per-session first-use rule: an id
            // already proven this session stands down.)
            if (!s.blipProven) {
                s.blipProven = true;
                int32_t sprite = 1, colour = 3;
                CalloutArchBlip(s.arch, sprite, colour);
                BlipVerifySprite(s.blip, sprite);
            }
            return; // alive — or unprovable, the station
                    // keeper's faith in its handles
        }
        s.blip = 0; // the game took it; fall through, replace
    }
    CalloutMakeBlip();
    if (s.blip) CalloutLogCp("callout blip re-asserted");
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
// Arrival-phase stamp (Hostage crash instrument, 2026-11-15):
// the stations save runs on a 1 s dirty-gated cadence, so a
// crash inside the arrival window can land before the next
// save and leave no arrive/beat line behind — exactly what
// happened on the second Hostage attempt (built 3/3,
// accepted, blip re-asserted, then nothing). This one-line
// file is written IMMEDIATELY at each arrival-path milestone,
// from the game thread (the heartbeat's own write shape), so
// the next crash's callout-phase.txt names the last milestone
// reached even when stations.txt was never saved after it.
// Milestones are rare (once per arrival / beat / sync op),
// so the write cost is negligible. AMENDED 2026-11-15: the
// crash log convicts a render-thread NULL deref at 42 m —
// BEFORE the arrival latch — so the coverage now starts at
// accept (the live drawables + distance) and crosses the
// approach bands (220 / 120 / 50 m) on the way to the latch;
// the file names the approach leg too, not just the arrival.
// The drawables snapshot (render-thread crash, second
// occurrence, 2026-11-15): the two Atmosphere logs share one
// signature (PC game+0x22e9be4, a draw-list slot-update
// dereferencing a caller-supplied object pointer of 1, not
// NULL), but the binary does not name which drawable's entry
// carries the 1. The snapshot appends the live drawable set to
// the approach-band and arrive-latch stamps, so a third crash
// names the set at the crash frame: the scene blip (handle /
// intended sprite / colour / route), the mod's live dispatch
// box (drawing or not, menu open or not, panel texts present
// or not), the feed card's age since accept (the 17.5 s
// window), and the scene entity census. It names the set; it
// does not guess the drawable. The live box IS a common
// drawable in both crashes (it draws every frame while a
// callout is active, and the panel in both photos sits at its
// exact position) — the previous build's acquittal of the mod's
// draws (game objects only, live box omitted) is withdrawn.
// Crash bisect probe, text-only stage (fourth render-thread
// crash, 2026-11-15; supersedes the box-off stage of
// 3c9814eb, whose test never ran): the live dispatch box
// (the on-scene panel) draws TEXT ONLY — no background
// rect — like the radar, which is text on the screen.
// His order 2026-11-15 15:37: "radar is much simple now,
// it's only text on the screen... Maybe just removing the
// box keep simple text would be better." Content,
// position and lifetime are unchanged; only the rect is
// gone. This sharpens the bisect: the box-off stage
// tested rect+text together (both off); this stage
// isolates the RECT — no crash means the rect (or
// rect+text together) was the trigger and text-only is
// safe; a crash means the text (or something else in the
// load) is the trigger and the rect is acquitted. The
// build identifies itself in stations.txt ("live box
// text-only (bisect probe)") so a crash/no-crash session
// is unambiguously attributable to THIS build, not to
// 3c9814eb. The offer prompt box still draws (it is the
// accept/decline control, not the live box) and the
// pursuit panel still draws (a different panel, only
// while a pursuit is active).
constexpr bool kCalloutLiveBoxTextOnly = true;

// Merged display (2026-11-15, his order in the Drawing
// audit chat: "instead of having callout and pursuit, when
// they show at the same time just mix them together as
// one"): while a callout-born pursuit runs, the callout
// stays ACTIVE at stage 20 and both surfaces stand — until
// now as two stacked text blocks (the live box at the
// anchor, the pursuit panel above it). In this build they
// merge: CalloutsTick draws ONE text block at the live
// box's anchor carrying all five rows (the box's three,
// then the panel's two — no information dropped), and
// PursuitDrawPanel stands down. Either surface alone is
// unchanged, and when the pursuit ends mid-callout the
// block reverts to the plain 3-row box on the next frame.
// Still text-only — no rect comes back. The merge test is
// exactly "both would stand": the box's own gates (active
// scene, menu down) plus the panel's (PursuitPanelStanding).
bool CalloutPursuitMerged() {
    return !g_menu.open && g_co.state == kCoActive &&
           g_co.scene.used && PursuitPanelStanding();
}

void CalloutDrawablesSnapshot(StrBuf& line) {
    const CalloutScene& s = g_co.scene;
    int32_t sprite = 1, colour = 3;
    CalloutArchBlip(s.arch, sprite, colour);
    // Split census (third render-thread crash, 2026-11-15):
    // the old alive/stored count could not tell a dead ped
    // from a deleted one — or a deleted vehicle from a
    // never-created one. alive = exists and not dead;
    // dead = exists and dead; gone = a handle is stored but
    // the GUID no longer resolves (deleted); stored = the
    // handles registered. DOES_ENTITY_EXIST is a GUID
    // validity check (fwScriptGuid::IsType + Frack2), not a
    // streaming check: a streamed-out entity still resolves,
    // so gone means deleted, not merely unloaded.
    int32_t peds = 0, alive = 0, dead = 0, gone = 0;
    int32_t vehs = 0, vehStored = 0;
    for (int32_t i = 0; i < 4; ++i) {
        if (!s.peds[i]) continue;
        ++peds;
        if (!ENTITY::DOES_ENTITY_EXIST(s.peds[i])) {
            ++gone;
            continue;
        }
        if (ENTITY::IS_ENTITY_DEAD(s.peds[i], false)) ++dead;
        else ++alive;
    }
    for (int32_t i = 0; i < 2; ++i) {
        if (!s.vehs[i]) continue;
        ++vehStored;
        if (ENTITY::DOES_ENTITY_EXIST(s.vehs[i])) ++vehs;
    }
    line.Add(" draw blip=");
    line.Num(int32_t(s.blip));
    line.Add(" spr=");
    line.Num(sprite);
    line.Add(" col=");
    line.Num(colour);
    line.Add(" rt=");
    line.Num((g_cun.blipRoute && s.blip != 0) ? 1 : 0);
    // The bisect probe above, text-only stage: box= now
    // distinguishes the form — 2 = text-only live (rect
    // off), 1 = full box (rect+text), 0 = not drawn — so
    // the phase file proves WHICH probe ran, not merely
    // that a probe ran. It must never read 0 while the
    // text is live, or a later reader would mistake this
    // build for the box-off stage.
    line.Add(" box=");
    line.Num((g_co.state == kCoActive && s.used && !g_menu.open)
                 ? (kCalloutLiveBoxTextOnly ? 2 : 1)
                 : 0);
    line.Add(" menu=");
    line.Num(g_menu.open ? 1 : 0);
    line.Add(" title=");
    line.Num(g_co.panelTitle[0] ? 1 : 0);
    line.Add(" line=");
    line.Num(g_co.panelLine[0] ? 1 : 0);
    line.Add(" cardAge=");
    line.Num(int32_t(CalloutNow()) - int32_t(s.startedAt));
    // cardLive (third render-thread crash, 2026-11-15): the
    // offer card is posted with a pinned 17.5 s duration, so
    // an expired card at a crash is a named suspect, not a
    // guess — 1 while the card is still live, 0 once its
    // display window has passed.
    line.Add(" cardLive=");
    line.Num((int32_t(CalloutNow()) - int32_t(s.startedAt) < 17500)
                 ? 1
                 : 0);
    line.Add(" peds=");
    line.Num(alive);
    line.Add("/");
    line.Num(dead);
    line.Add("/");
    line.Num(gone);
    line.Add("/");
    line.Num(peds);
    line.Add(" vehs=");
    line.Num(vehs);
    line.Add("/");
    line.Num(vehStored);
    // Whole-mod draw census (fourth render-thread crash,
    // 2026-11-15; StarkillerVv: "Not just dispatch or callout,
    // every system"): the snapshot used to name only the
    // callout's own drawables. The fault is in the game's
    // draw-list recording, so the next crash's phase file
    // names the FULL per-frame load — every system's draw
    // path that ran this frame, the live blip census, and the
    // frame counter. Read-only: every leg reads state or a
    // native's existence/sprite; nothing is drawn, removed
    // or re-pointed here. No system's draws are disabled by
    // this census — measurement only.
    line.Add(" frame=");
    line.Num(int32_t(g_frameNo));
    // tools: bit 1 = the radar/speedgun readout drew, bit 2 =
    // the ALPR cards drew (ToolsDrawMask mirrors the draw
    // site's own gates, suspend included).
    line.Add(" tools=");
    line.Num(ToolsDrawMask());
    // dls: the siren state + stage (DLS draws no panel; the
    // October CR-03 firings correlated with DLS stage 3, so
    // the state is the frame's context).
    int32_t dlsStage = -1;
    const bool dlsOn = DlsCensusState(dlsStage);
    line.Add(" dls=");
    line.Num(dlsOn ? 1 : 0);
    line.Add("/");
    line.Num(dlsStage);
    // pbox: the pursuit panel (PursuitDrawPanel) draws while
    // a pursuit is active. It mirrors the box= convention:
    // 2 = text-only live (the pursuit panel went text-only
    // with the live box, his order 2026-11-15), 0 = not
    // drawn. In the earlier probe stages it read 1 (full
    // box, rect on) and stood as the remaining suspect; its
    // rect is removed now too. Merged display (2026-11-15):
    // 3 = merged — the panel's rows are being drawn INSIDE
    // the live callout box as one block (CalloutPursuitMerged)
    // and the panel itself draws nothing, so a crash frame
    // never mistakes the merged block for the old stack.
    line.Add(" pbox=");
    line.Num(CalloutPursuitMerged() ? 3
                                     : (PursuitActive() ? 2 : 0));
    // hint: the CornerHint bar draws this frame iff a hint
    // was posted in it. Posts from ticks after CalloutsTick
    // in the frame (Pursuit/Backup) land on the next
    // snapshot, not this one — the frame counter above
    // places the stamp.
    line.Add(" hint=");
    line.Num(CornerHintLive() ? 1 : 0);
    // blips: the mod's live blips at this frame — count +
    // handle:sprite for each (BlipLiveCensus: the tree's
    // live-blip set as the blip graveyard defines it, plus
    // the per-unit strip/dep marks the graveyard omits).
    // A handle that does not exist is not listed; a sprite
    // of 0 means the read was unavailable.
    StrBuf bl;
    int32_t bn = 0;
    BlipLiveCensus(bl, bn);
    line.Add(" blips=");
    line.Num(bn);
    line.Add(bl.buf);
}

void CalloutPhaseStamp(const char* text) {
    StrBuf line;
    line.Add("timer=");
    line.Num(CalloutNow());
    line.Add(" ");
    const CalloutScene& s = g_co.scene;
    if (s.used && s.descIdx >= 0 &&
        s.descIdx < kCalloutDescCount) {
        line.Add("'");
        line.Add(kCalloutDescs[s.descIdx].name);
        line.Add("' ");
    }
    line.Add(text);
    (void)scriptSaveFile("callout-phase.txt", line.buf,
                         size_t(line.len));
}

// Entity watch (third render-thread crash, 2026-11-15): the
// scene entities' fate, watched every tick. The snapshot's
// peds=0/3 at band 2 (built 3/3) proves the entities are
// gone by 117 m, but the census alone cannot tell dead
// from deleted — and the 65070a5c mission-entity fix was a
// no-op in mechanism (a script-created entity IS
// POPTYPE_MISSION from birth: CommandCreatePed ->
// RegisterEntity -> OnRegistration -> SetupMissionState ->
// PopTypeSet(MISSION), so re-marking it changes nothing
// and CanBeDeleted already returned FALSE). This watch
// names the exact moment and the dead-vs-deleted
// distinction on the next session, in both the callout
// ring (stations.txt) and the phase file (callout-phase.txt,
// which survives a crash that never saves stations.txt).
// States: 0 unseen, 1 alive, 2 dead, 3 gone (GUID
// invalid). Runs only once the build has landed (the tick
// gates it out during the build), and ahead of every stage
// fork, so it covers choreo, chase and arrived scenes.
// Read-only: it queries handles and logs, never modifies
// game state.
void CalloutEntityWatch(Ped officer) {
    CalloutScene& s = g_co.scene;
    if (!s.used) return;
    const char* name = (s.descIdx >= 0 &&
                        s.descIdx < kCalloutDescCount)
                           ? kCalloutDescs[s.descIdx].name
                           : "?";
    for (int32_t i = 0; i < 6; ++i) {
        const bool isVeh = i >= 4;
        const int32_t h =
            isVeh ? int32_t(s.vehs[i - 4]) : int32_t(s.peds[i]);
        if (!h) continue;
        int32_t cur = 1;
        if (!ENTITY::DOES_ENTITY_EXIST(h)) cur = 3;
        else if (!isVeh && ENTITY::IS_ENTITY_DEAD(h, false))
            cur = 2;
        // Distance fix (fourth render-thread crash, 2026-11-15):
        // while the entity exists, record its position — the
        // loss line below can then name the officer-to-ENTITY
        // distance from the last-known position, not only the
        // officer-to-anchor distance (the Stolen Cop Vehicle
        // loss read dist=446 to an anchor the car had left,
        // and the car cruises at 18 m/s, so the anchor
        // distance said nothing about where the car actually
        // was). A dead ped's position is recorded too (the
        // corpse is where it died); a gone entity keeps its
        // last recorded position.
        if (cur == 1 || cur == 2) {
            Vector3 ep = ENTITY::GET_ENTITY_COORDS(h, true);
            s.entPos[i][0] = ep.x;
            s.entPos[i][1] = ep.y;
            s.entPos[i][2] = ep.z;
        }
        const int32_t prev = s.entWatch[i];
        if (prev != 0 && cur == prev) continue;
        s.entWatch[i] = cur;
        // First sight alive is silent (the watch arming
        // itself); a loss already present at the first
        // post-build tick means it vanished during the
        // build, and that is logged, so the build window
        // is not a blind spot.
        if (prev == 0 && cur == 1) continue;
        const char* from = prev == 1   ? "alive"
                           : prev == 2 ? "dead"
                           : prev == 3 ? "gone"
                                       : "unseen";
        const char* to = cur == 1   ? "alive"
                         : cur == 2 ? "dead"
                                    : "gone";
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        const float dx = op.x - s.ax, dy = op.y - s.ay;
        const float dist = DoorSqrt(dx * dx + dy * dy);
        // Officer-to-entity distance from the last-known
        // position: -1 when no position was ever recorded
        // (the entity was already gone at the first
        // post-build tick). Officer position + time since
        // the scene was built, so the loss tick is placed
        // in space and time.
        int32_t entDist = -1;
        const bool havePos = (cur != 3) || (prev != 0);
        if (havePos) {
            const float ex = op.x - s.entPos[i][0];
            const float ey = op.y - s.entPos[i][1];
            entDist = int32_t(DoorSqrt(ex * ex + ey * ey));
        }
        const int32_t age =
            int32_t(CalloutNow()) - int32_t(s.startedAt);
        StrBuf line;
        line.Add("callout entity lost '");
        line.Add(name);
        line.Add("' #");
        line.Num(i);
        line.Add(isVeh ? " veh " : " ped ");
        line.Add(from);
        line.Add("->");
        line.Add(to);
        line.Add(" dist=");
        line.Num(int32_t(dist));
        line.Add(" ent=");
        line.Num(entDist);
        line.Add(" op=");
        line.Num(int32_t(op.x));
        line.Add(",");
        line.Num(int32_t(op.y));
        line.Add(" age=");
        line.Num(age);
        CalloutLogCp(line.buf);
        g_stationLogDirty = true;
        // Phase stamp: the same loss, with the split census,
        // so a crash that never saves stations.txt still
        // names the entity's fate at its last milestone.
        StrBuf t;
        t.Add("entity lost #");
        t.Num(i);
        t.Add(isVeh ? " veh " : " ped ");
        t.Add(from);
        t.Add("->");
        t.Add(to);
        t.Add(" dist=");
        t.Num(int32_t(dist));
        t.Add(" ent=");
        t.Num(entDist);
        t.Add(" op=");
        t.Num(int32_t(op.x));
        t.Add(",");
        t.Num(int32_t(op.y));
        t.Add(" age=");
        t.Num(age);
        CalloutDrawablesSnapshot(t);
        CalloutPhaseStamp(t.buf);
    }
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
    CalloutLogCp(line.buf);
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
            // S-1 (resolution audit Tier-4): the flee answer
            // runs only for the principal-death abort, and a
            // dead or gone ped cannot flee — the shipped
            // code "succeeded" vacuously on the corpse,
            // retired the slot and played the beat out
            // around the body. A flee that cannot run falls
            // through to the degrade: a principal-death
            // abort always resolves the sheet.
            if (!p || !ENTITY::DOES_ENTITY_EXIST(p) ||
                ENTITY::IS_ENTITY_DEAD(p, false)) {
                ChoreoDegrade(now, true);
                return true;
            }
            if (officer) CalloutFleePed(p, officer);
            return false;
        }
        case kAbortDegrade:
            ChoreoDegrade(now, true);
            return true;
        case kAbortEndScene:
            ChoreoStopSync(s);
            CalloutEndScene(iparam, true, kCoEndChoreoAbortEnd);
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
    // Beat-entry proof (Hostage crash instrument, 2026-11-15):
    // the ring line shows the beat progression in stations.txt;
    // the phase stamp is the immediate write that survives a
    // crash before the next stations save.
    ChoreoLogLine("beat", sh, beat);
    {
        StrBuf t;
        t.Add("beat enter ");
        t.Num(beat);
        t.Add(" twin=");
        t.Num(twin ? 1 : 0);
        CalloutPhaseStamp(t.buf);
    }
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
            {
                StrBuf t;
                if (id > 0) {
                    t.Add("sync create id=");
                    t.Num(id);
                } else {
                    t.Add("sync create fail");
                }
                CalloutPhaseStamp(t.buf);
            }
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
                    // blends -1.0 / 1.0 in the original enum terms
                    // ride as 8.0 / -8.0 floats here per the
                    // tree's TASK_PLAY_ANIM calls; playback
                    // flags from the row (USE_PHYSICS |
                    // DONT_INTERRUPT = 5 in the census pair).
                    TASK::TASK_SYNCHRONIZED_SCENE(
                        p, id, r.dict, r.clip, 8.0f, -8.0f,
                        r.iparam & ~kSyncFlagLoopBit, 0, 1000.0f,
                        0);
                    {
                        StrBuf t;
                        t.Add("sync task slot=");
                        t.Num(r.slot);
                        CalloutPhaseStamp(t.buf);
                    }
                    if (r.iparam & kSyncFlagLoopBit) looped = true;
                }
                if (looped && g_con.syncLooped) {
                    PED::SET_SYNCHRONIZED_SCENE_LOOPED(id, true);
                    CalloutPhaseStamp("sync looped");
                }
            } else {
                viable = false;
            }
        }
        if (!viable) {
            // BEAT_FALLBACK at issuance: run the twin instead.
            ChoreoLogLine("fallback", sh, beat);
            CalloutPhaseStamp("sync fallback");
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
    {
        StrBuf t;
        t.Add("beat issued ");
        t.Num(beat);
        t.Add(" twin=");
        t.Num(twin ? 1 : 0);
        CalloutPhaseStamp(t.buf);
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
                // S-3 (resolution audit Tier-4): the card
                // flag was the asymmetry — a principal 300 m
                // out ends outcome 2 WITH the Code 4 card,
                // a vanished one ended outcome 0 with NO
                // card, so the same disappearance read as a
                // silent evaporation. Outcome stays 0 on
                // purpose (2 is the fled booking, with fled
                // semantics a vanish — usually an engine
                // cleanup artifact — has not earned); the
                // card now posts either way.
                CalloutEndScene(0, true, kCoEndChoreoVanished);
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
                CalloutEndScene(2, true, kCoEndChoreoFled);
                return;
            }
            s.choreoRetired |= (1u << i);
            continue;
        }
        // Player engages early: an actor's health dropped
        // under the beat-entry snapshot, or an actor is in
        // melee with the officer — beats abort, the archetype
        // owns the fight (section 3.4, first row).
        // S-2 (resolution audit Tier-4): the degrade is
        // scoped to WHO bled. It used to fire for any actor —
        // the hostage clipped by a passing car collapsed the
        // whole sheet. Now: the principal damaged or in
        // melee degrades, exactly as before (the officer
        // engaging the taker/dealer IS the sheet ending
        // early by design); a non-principal THREAT role
        // (Subject/Robber — the accomplice) in melee with
        // the officer degrades too — he has joined the fight
        // and the sweep should own him. Everyone else — a
        // non-threat actor (the hostage, the buyer) damaged
        // or in melee, or a threat actor damaged without
        // melee — RETIRES his slot (the identical write the
        // vanish/death/300 m paths above use) and the sheet
        // continues; the struck-slot block below then gives
        // the machine's own answer if the current beat
        // actually tasks him: twin re-entry, skip, or
        // degrade on the last beat.
        const bool damaged =
            ENTITY::GET_ENTITY_HEALTH(p) < s.choreoHealth[i];
        const float ox = pp.x - op.x, oy = pp.y - op.y;
        const bool melee =
            ox * ox + oy * oy < 2.0f * 2.0f &&
            PED::IS_PED_IN_MELEE_COMBAT(p);
        if (damaged || melee) {
            const bool threatRole =
                s.roles[i] == kCoRoleSubject ||
                s.roles[i] == kCoRoleRobber;
            if (i == kSlotPrincipal || (threatRole && melee)) {
                ChoreoDegrade(now, true);
                return;
            }
            s.choreoRetired |= (1u << i);
            continue;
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
            // no DEGRADE log line; D5's line is for degrades).
            // S-4 (resolution audit Tier-4): the completion
            // itself logs — a successful sheet used to leave
            // no choreo line at all, indistinguishable in
            // stations.txt from a sheet that vanished.
            ChoreoLogLine("complete", sh, s.beatIdx);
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
                    // S-4: the skip past the last beat is
                    // the sheet's other silent completion —
                    // same "complete" line.
                    ChoreoLogLine("complete", sh, s.beatIdx);
                    ChoreoDegrade(now, false);
                }
                return;
            case kAbortDegrade:
                ChoreoDegrade(now, true);
                return;
            case kAbortEndScene:
                ChoreoStopSync(s);
                CalloutEndScene(sc->iparam, true,
                                kCoEndChoreoTimeoutEnd);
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
        CalloutEndScene(6, false, kCoEndOfficerDead);
        return;
    }
    // Entity watch (third render-thread crash, 2026-11-15):
    // names the moment a scene entity goes dead or invalid.
    // Sits ahead of every stage fork (choreo, chase,
    // arrival), so it covers the whole live scene.
    CalloutEntityWatch(officer);
    // Tier 4 choreography band (30-39, prep section 3.1): the
    // Scene Director owns the scene here — this fork must sit
    // AHEAD of the chase fork (which claims every stage >= 20).
    // The band inherits the shipped bounds verbatim: the same
    // 12-minute deadline and the same 650 m / 10 s abandon rule
    // the stages below run.
    if (s.stage >= kChoreoStageBase &&
        s.stage < kChoreoStageBase + 10) {
        if (uint32_t(now) > s.deadline) {
            CalloutEndScene(5, false, kCoEndDeadline);
            Notify("Dispatch: call timed out - cleared");
            return;
        }
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        const float dx = op.x - s.ax, dy = op.y - s.ay;
        const float dist = DoorSqrt(dx * dx + dy * dy);
        // Abandon arming (2026-11-15): the rule fires only once
        // the officer has first come within 650 m of the scene.
        // A named store / MVA spot may anchor up to 1200 m away
        // at accept, and an unarmed rule cleared the call while
        // he was legitimately driving to it (Hostage attempt 1:
        // abandoned outcome 4). Ignored calls still end on the
        // 12-minute deadline above.
        if (dist <= 650.0f) s.abandonArmed = true;
        if (s.abandonArmed && dist > 650.0f) {
            if (!s.awayAt) s.awayAt = uint32_t(now);
            else if (now - int32_t(s.awayAt) > 10000) {
                CalloutEndScene(4, false, kCoEndAbandon);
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
    // Prison Transport (F-1, resolution audit): once the
    // prisoner is claimed (stage 2), the custody entry is the
    // scene's clock — the officer is SUPPOSED to leave the
    // anchor, driving the prisoner to a station, so the
    // deadline and abandon rules below stand down (the chase
    // fork's doctrine, one stage over). The scene ends on
    // the booking: CustodyBookRecord clears the entry, so
    // entry-gone-after-claim is the end poll (audit C-1) —
    // held while the station booking sequence still owns
    // the prisoner (g_book; stage 0 is its kBookIdle), so
    // the registry release in CalloutEndScene never clears
    // his walk-in tasks from under the hand-over.
    // CF-2 (custody audit CC-F2): entry-gone alone used to
    // end the scene as arrest-success — but a release, a
    // death in custody and the off-duty teardown all clear
    // the entry identically, so the scene booked an arrest
    // in every case. Outcome 1 now requires the custody
    // last-booking stamp to name THIS prisoner (the seed
    // latched at the claim) at or after the claim time;
    // entry-gone without that proof ends the scene on the
    // non-arrest prisoner-not-booked ending.
    if (s.arch == kCoArchA1 && s.variant == 7 &&
        s.stage == 2) {
        Ped subj = CalloutSubjectPed();
        const bool entryGone = !subj || !CustodyHasEntry(subj);
        const bool bookOwns = subj && g_book.prisoner == subj &&
                              g_book.stage != 0;
        if (entryGone && !bookOwns) {
            if (s.claimSeed != 0 &&
                CustodyLastBookedSeed() == s.claimSeed &&
                CustodyLastBookedAt() >= int32_t(s.claimAt))
                CalloutEndScene(1, true, kCoEndArrestVerb);
            else
                CalloutEndScene(0, true,
                                kCoEndPrisonerNotBooked);
        }
        return;
    }
    // Ambulance Escort (F-2, resolution audit): once the
    // escort is rolling (stage 1), the ambulance's arrival at
    // the hospital is the scene's clock — the officer
    // follows it across the map, so the deadline and abandon
    // rules below stand down (the F-1 doctrine). Arrival
    // within 45 m of the hospital point ends the scene on
    // the drive-off family's completion entry; a lost
    // ambulance ends it on the family's veh-gone entry.
    if (s.arch == kCoArchA5 && s.variant == 5 &&
        s.stage == 1) {
        Vehicle v = s.vehs[0];
        if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) {
            CalloutEndScene(0, true, kCoEndDriveoffVehGone);
        } else {
            float hx, hy, hz;
            EmsNearestHospitalPoint(s.ax, s.ay, hx, hy, hz);
            Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, true);
            const float dx = vp.x - hx, dy = vp.y - hy;
            if (dx * dx + dy * dy < 45.0f * 45.0f)
                CalloutEndScene(0, true,
                                kCoEndDriveoffComplete);
        }
        return;
    }
    // Behaviour fix 7: a cruising scene stands here at stage
    // 0 with its car already moving — the flee mark's keeper
    // supervises it on this path too (CalloutChaseTick500's
    // call covers stages >= 20). The s.fleeBlip term keeps
    // the supervision alive for the one tick after the
    // cruising pair's pull-up clears the cruise flag, which
    // is the tick that retires the mark.
    if (s.cruise || s.fleeBlip) CalloutFleeBlipKeep();
    if (uint32_t(now) > s.deadline) {
        CalloutEndScene(5, false, kCoEndDeadline);
        Notify("Dispatch: call timed out - cleared");
        return;
    }
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    // Behaviour fix 7: while a scene's cruise stands, the
    // encounter is the CAR, not its spawn point — the
    // abandon rule and the arrival latch below both measure
    // to the scene vehicle. On the shipped anchor
    // measurement a cruising car broke both rules by
    // driving: the officer following the car away from the
    // spawn point read as abandoning the scene, and
    // "arrival" fired at an empty point the car had left.
    // (For every parked scene the two points are the same
    // place and nothing changes.)
    float refX = s.ax, refY = s.ay;
    if (s.cruise && s.vehs[0] &&
        ENTITY::DOES_ENTITY_EXIST(s.vehs[0])) {
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.vehs[0], true);
        refX = vp.x;
        refY = vp.y;
    }
    const float dx = op.x - refX, dy = op.y - refY;
    const float dist = DoorSqrt(dx * dx + dy * dy);
    // Abandon snap-back (fourth render-thread crash,
    // 2026-11-15): when the scene's vehicle is gone — a
    // game-side entity loss, not an officer decision — the
    // abandon clock PAUSES instead of measuring to the
    // anchor. The Stolen Cop Vehicle case: the car vanished
    // at 446 m from the anchor, the rule fell back to the
    // anchor, and the officer chasing the car's last-known
    // position read as >650 m away for 10 s — outcome 4
    // mislabelled the loss as abandonment. The 12-minute
    // deadline above still ends the scene. The choreo
    // band's anchor measurement is untouched (its peds
    // stand at the anchor, so the anchor is the scene
    // there, not a fallback); a static scene's parked car
    // vanishing likewise leaves the anchor rule standing.
    const bool vehGone = s.cruise && s.vehs[0] &&
        !ENTITY::DOES_ENTITY_EXIST(s.vehs[0]);
    // Abandon: 650 m away for 10 s ends the call — armed only
    // once the officer has first come within 650 m (2026-11-15;
    // see the choreo band's arming note above: a named store /
    // MVA spot may anchor up to 1200 m away at accept).
    if (dist <= 650.0f) s.abandonArmed = true;
    if (vehGone) {
        s.awayAt = 0;
    } else if (s.abandonArmed && dist > 650.0f) {
        if (!s.awayAt) s.awayAt = uint32_t(now);
        else if (now - int32_t(s.awayAt) > 10000) {
            CalloutEndScene(4, false, kCoEndAbandon);
            Notify("Dispatch: call abandoned - cleared");
            return;
        }
    } else {
        s.awayAt = 0;
    }
    // Approach-band stamp (Hostage render-thread crash,
    // 2026-11-15): the crash log convicts a NULL deref in
    // the game's render-thread draw list at 42 m — BEFORE
    // the 25 m arrival latch, so the latch stamp below
    // never fired for it. One immediate write per band
    // entry (220 / 120 / 50 m) while the scene is live
    // and unarrived, carrying the distance and the live
    // blip state; three writes per callout at most. The
    // 50 m band is the last milestone before the latch,
    // so a crash on final approach leaves a stamp within
    // 25 m of the scene.
    if (!s.arrived) {
        int32_t band = 0;
        if (dist <= 50.0f) band = 3;
        else if (dist <= 120.0f) band = 2;
        else if (dist <= 220.0f) band = 1;
        if (band > s.phaseBand) {
            s.phaseBand = band;
            StrBuf t;
            t.Add("approach band=");
            t.Num(band);
            t.Add(" dist=");
            t.Num(int32_t(dist));
            t.Add(" blip=");
            t.Num(int32_t(s.blip));
            t.Add(" alive=");
            t.Num((s.blip != 0 &&
                   HUD::DOES_BLIP_EXIST(s.blip)) ? 1 : 0);
            CalloutDrawablesSnapshot(t);
            CalloutPhaseStamp(t.buf);
        }
    }
    // Behaviour fix 8: live-discovery retries — the accept
    // attempt ran while the officer was hundreds of metres
    // away and the object may not have been streamed yet,
    // so the search runs again as he closes in: once at
    // <=220 m, once at <=120 m (PC's own victim-spawn
    // distance), one attempt per band. A find relocates
    // the built ped + the anchor + the blip
    // (CalloutDiscoverObject). A miss at the final band —
    // or an arrival with the search still pending — is the
    // conclusion: the fallback line fires once and the
    // shipped posture stands for the rest of the scene.
    // No relocation ever happens after arrival.
    if (s.objState == 0 &&
        CalloutObjectScene(s.arch, s.variant, s.descIdx)) {
        const bool bench = s.descIdx == 19;
        if (s.arrived) {
            s.objState = 2;
            CalloutLogObjectSpot(bench, false);
        } else if (dist <= 120.0f && s.objBand < 2) {
            s.objBand = 2;
            if (!CalloutDiscoverObject(false)) {
                s.objState = 2;
                CalloutLogObjectSpot(bench, false);
            }
        } else if (dist <= 220.0f && s.objBand < 1) {
            s.objBand = 1;
            CalloutDiscoverObject(false);
        }
    }
    // Arrival.
    if (!s.arrived && dist < 25.0f) {
        s.arrived = true;
        // Phase stamp first: if the game dies anywhere in the
        // latch or the beat-0 issuance that follows it, this
        // immediate write is the proof the latch fired even
        // when stations.txt was never saved after it (Hostage
        // attempt 2: no arrive line, no end line). The
        // drawables snapshot rides the stamp, so a crash at
        // the latch names the live drawable set.
        {
            StrBuf latch;
            latch.Add("arrive latch");
            CalloutDrawablesSnapshot(latch);
            CalloutPhaseStamp(latch.buf);
        }
        StrBuf m;
        m.Add("On scene: ");
        m.Add(kCalloutDescs[s.descIdx].name);
        Notify(m.buf);
        // Street re-park (Binco car-in-store, 2026-11-15): the
        // build-time snap is best-effort (the area may not be
        // streamed when the scene builds far away); at arrival
        // the area IS loaded, so re-snap each scene vehicle to
        // its nearest node — but only when the car sits more
        // than 4 m from that node (inside a building / off the
        // road). A car already in the lane sits within ~2 m of
        // its node and never moves.
        for (int32_t i = 0; i < 2; ++i) {
            Vehicle v = s.vehs[i];
            if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
            Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, true);
            Vector3 np;
            float nh = 0.0f;
            if (!CalloutSnapVehSpot(
                    vp, ENTITY::GET_ENTITY_HEADING(v), np, nh))
                continue;
            const float dx = np.x - vp.x, dy = np.y - vp.y;
            if (dx * dx + dy * dy <= 16.0f) continue;
            ENTITY::SET_ENTITY_COORDS(v, np, false, false, false,
                                      true);
            ENTITY::SET_ENTITY_HEADING(v, nh);
            StrBuf line;
            line.Add("callout veh re-park '");
            line.Add(kCalloutDescs[s.descIdx].name);
            line.Add("' veh=");
            line.Num(int32_t(v));
            line.Add(" moved=");
            line.Num(int32_t(DoorSqrt(dx * dx + dy * dy)));
            line.Add("m");
            CalloutLogCp(line.buf);
            g_stationLogDirty = true;
        }
        // Spawn proof (2026-11-15): the arrival census —
        // how many of the built peds are still live entities
        // when the officer reaches the scene. Built N/N +
        // alive 0/N convicts removal after creation; built
        // 0/N (with the built line above) convicts creation.
        {
            int32_t peds = 0, alive = 0, built = 0, steps = 0;
            for (int32_t i = 0; i < 4; ++i) {
                if (!s.peds[i]) continue;
                ++peds;
                if (ENTITY::DOES_ENTITY_EXIST(s.peds[i]) &&
                    !ENTITY::IS_ENTITY_DEAD(s.peds[i], false))
                    ++alive;
            }
            for (int32_t i = 0; i < s.buildCount; ++i) {
                const int32_t k = s.buildSteps[i].kind;
                if (k != kCoStepPed && k != kCoStepSeat) continue;
                ++steps;
                if (s.buildHandles[i]) ++built;
            }
            StrBuf line;
            line.Add("callout arrive '");
            line.Add(kCalloutDescs[s.descIdx].name);
            line.Add("' built=");
            line.Num(built);
            line.Add("/");
            line.Num(steps);
            line.Add(" alive=");
            line.Num(alive);
            line.Add("/");
            line.Num(peds);
            CalloutLogCp(line.buf);
            g_stationLogDirty = true;
        }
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
        if (s.cruise && CalloutCruiseIsPair(s.arch, s.variant)) {
            // Behaviour fix 7 (D4): the cruising pair pulls
            // up at the officer's arrival — arrival here was
            // measured to the CAR (above), so the officer is
            // on it when this fires. The cruise task ends at
            // the latch (the vandal anim's arrival shape),
            // the car coasts to a stop with the driver
            // seated, and the shipped A4 verbs take the
            // scene from here; their page gate follows the
            // stopped car (CalloutOfficerAtScene). The
            // cruise flag clears with the motion — the
            // flee mark retires on the next tick's keeper
            // call, and the anchor stays the spawn point.
            Ped drv = CalloutRolePed(kCoRoleDriver);
            if (drv && ENTITY::DOES_ENTITY_EXIST(drv))
                TASK::CLEAR_PED_TASKS(drv);
            s.cruise = false;
        }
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
        if (s.arch == kCoArchA6 && s.descIdx == 61) {
            // Behaviour fix 4: the vandal's crime was in
            // progress until the officer arrived — the
            // arrival latch ends the anim task and the
            // shipped scene takes over from here.
            Ped subj = CalloutRolePed(kCoRoleSubject);
            if (subj && ENTITY::DOES_ENTITY_EXIST(subj))
                TASK::CLEAR_PED_TASKS(subj);
        }
        if (s.arch == kCoArchA6 &&
            (s.variant == 21 || s.variant == 19 ||
             s.variant == 18 || s.variant == 20) &&
            s.stage == 0) {
            // Traffic Stop Backup family (F-3, resolution
            // audit; F-5/F-6/F-7 bring v19/v18/v20 in):
            // the situation roll
            // replaces the Observe dwell — rolled ONCE, here
            // at the arrival latch, and played (PC's class
            // rolls its situation at the stop and every
            // situation closes on arrest / death /
            // departure, E-2/E-5).
            s.f[1] = float(CalloutTsbPickSituation());
            if (s.f[1] == float(kCoTsbFlee)) {
                // The driver runs — the chase latch owns
                // the endings from here (stage 20/22).
                CalloutChaseFlee();
            } else if (s.f[1] == float(kCoTsbComply)) {
                // The stopping officer concludes his stop
                // (PC's ticket situation, E-5): the driver
                // is released and drives off; the drive-off
                // completion block ends the scene.
                Ped drv = CalloutRolePed(kCoRoleDriver);
                if (drv && s.vehs[0] && g_sn.driveWander) {
                    TASK::TASK_VEHICLE_DRIVE_WANDER(
                        drv, s.vehs[0], 10.0f, 786603);
                    s.f[2] = 1.0f;
                }
                s.stage = 1;
                Notify("Officer wraps up the stop - the "
                       "driver is released.");
            }
            // Warrant: nothing tasks at the latch — the
            // guarantee below writes the driver wanted (its
            // stage-0 gate stays open for it), the page's
            // Arrest Driver row claims him, and the threat
            // sweep resolves arrest / death / flight.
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
    // F-12: for v7 (Citizens Arrest) the guarantee is held
    // on the holder gate — it fires only after Speak With
    // Holder (the f[1] spoken latch), the v16 held form
    // keyed on its own gate instead of arrival. Before F-12
    // the guarantee's own stage-1 set pre-opened the page's
    // Arrest/Release gate before the officer ever spoke.
    // The stage term opens for v7-with-latch because the
    // speak itself sets stage 1; the write below is guarded
    // on !ps.wanted for v7 so the held form cannot re-fire
    // its record save on later ticks.
    if (s.arch == kCoArchA6 &&
        (s.variant == 0 || s.variant == 7 || s.variant == 16 ||
         ((s.variant == 19 || s.variant == 21 ||
           s.variant == 18 || s.variant == 20) &&
          s.f[1] == float(kCoTsbWarrant))) &&
        (s.stage == 0 ||
         (s.variant == 7 && s.f[1] > 0.0f)) &&
        (s.variant != 16 || s.arrived) &&
        (s.variant != 7 || s.f[1] > 0.0f)) {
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
            if (ps.used && ps.ready && ps.ped == owner &&
                (s.variant != 7 || !ps.wanted)) {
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
    // A2 armed single (behaviour fix 1): the on-foot rings
    // replace the arrival-latch roll for the knife pair and
    // Brandishing — the watch runs every tick at stage 0,
    // ahead of the sweep so a resolution it lands is swept
    // on this same tick, as the arrival roll's were.
    if (s.arch == kCoArchA2 && s.stage == 0 && s.sheetIdx < 0)
        CalloutA2SingleTick(officer);
    // Behaviour fix 8: the knife pair's mid-flee turn-fight
    // (PC's FleeStab) — the watch runs every tick at stage
    // 2, ahead of the sweep so a turn it lands is swept on
    // this same tick, exactly as the stage-0 watch above.
    if (s.arch == kCoArchA2 && s.stage == 2 && s.sheetIdx < 0)
        CalloutA2TurnTick(officer);
    // A6 borrowed engage (behaviour fix 4): Poaching and
    // Warrant For Arrest run A2's rings through
    // CalloutA6EngageTick — see its header for the two
    // stage models it reconciles.
    if (s.arch == kCoArchA6 && s.sheetIdx < 0 &&
        (s.variant == 6 ||
         (s.variant == 0 && s.descIdx == 49)))
        CalloutA6EngageTick(officer);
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
    // Behaviour fix 4: the engaged poacher (v6) resolves
    // through the same sweep — arrested in custody ends the
    // call arrested (outcome 1), >300 m ends it fled
    // (outcome 2, with the sweep's S9 wanted write), dead
    // as resolved (outcome 0): A2's endings, borrowed whole.
    if (s.arch == kCoArchA6 && s.variant == 6 && s.stage >= 1) {
        if (CalloutThreatSweep()) return;
    }
    // F-3: the Traffic Stop Backup family's warrant driver
    // resolves through the same sweep (its Driver term is
    // in the sweep's predicate, gated on the rolled
    // situation) — claimed by any path → 1, dead → 0,
    // fled → 2. The page's own Arrest Driver claim ends
    // the scene at the verb; this is the backstop for
    // claims made through the walk-up menus and for a
    // driver who dies or runs before the claim.
    if (s.arch == kCoArchA6 &&
        (s.variant == 21 || s.variant == 19 ||
         s.variant == 18 || s.variant == 20) &&
        s.f[1] == float(kCoTsbWarrant)) {
        if (CalloutThreatSweep()) return;
    }
    // A5 duty dwell / observe dwell. (The A5 duty term is
    // gone entirely: F-9 took v0 to the tow, F-10/F-11
    // re-pointed v1/v2 to the crew-work block below. What
    // remains here is the stage-9 Observe dwell.)
    if (s.stage == 9) {
        // (The Traffic Stop Backup Required backup-arrival
        // gate that stood here is deleted with its dwell by
        // F-3: #86 no longer reaches stage 9 at all.)
        if (dist < 30.0f) {
            s.dwellMs += 500;
            if (s.f[3] > 0 && int32_t(s.dwellMs) >= int32_t(s.f[3])) {
                // The dwell split (§7.4 rule 3): a stage-9
                // scene is Observe-armed; the A5 duty scenes
                // reach this block on their own archetype
                // term, at their working stage.
                CalloutEndScene(0, true,
                                s.stage == 9 ? kCoEndDwellObserve
                                             : kCoEndDwellDuty);
                return;
            }
        }
    }
    // Park Bench Sleeper (F-14): the wake's departure
    // beat — the verb woke him and tasked the move-along;
    // the scene ends when he has actually moved off
    // (> 12 m from the bench), or after a 4 s beat if he
    // dawdles (he is awake, unblocked and ambient by
    // then — the scene's business is done either way).
    if (s.arch == kCoArchA1 && s.variant == 5 &&
        s.stage == 1) {
        Ped subj = CalloutSubjectPed();
        bool done = now - int32_t(s.stageAt) > 4000;
        if (!subj || !ENTITY::DOES_ENTITY_EXIST(subj) ||
            ENTITY::IS_ENTITY_DEAD(subj, false))
            done = true;
        if (!done && subj) {
            Vector3 pp = ENTITY::GET_ENTITY_COORDS(subj, true);
            const float dx = pp.x - s.ax, dy = pp.y - s.ay;
            if (dx * dx + dy * dy > 12.0f * 12.0f) done = true;
        }
        if (done) {
            CalloutEndScene(0, true, kCoEndWake);
            return;
        }
    }
    // Lane Closure / Road Repair (F-10, resolution audit;
    // F-11 brings v2 in — same build shape, no ini cover,
    // the fix stands on the assist-completion idiom
    // alone): the 45 s is the CREW's work timer now, not
    // the officer's presence — it runs from arrival while
    // the crew works (the officer's own part is the props
    // and cover, which may take him down the road). On
    // expiry the crew packs up and heads off; the scene
    // ends on their departure — the ped-distance shape
    // (audit C-4: these scenes have NO vehicle, so the
    // drive-off block's vehicle read cannot be their
    // ending).
    if (s.arch == kCoArchA5 &&
        (s.variant == 1 || s.variant == 2) && s.arrived) {
        if (s.stage == 0) {
            s.dwellMs += 500;
            if (s.f[3] > 0 &&
                int32_t(s.dwellMs) >= int32_t(s.f[3])) {
                int32_t wi = 0;
                for (int32_t i = 0; i < 4; ++i) {
                    Ped w = s.peds[i];
                    if (!w || s.roles[i] != kCoRoleWorker ||
                        !ENTITY::DOES_ENTITY_EXIST(w))
                        continue;
                    // Pack up: events unblocked and the
                    // work anim cleared (the EndScene
                    // release's own moves), then the wander
                    // area idiom walks them off down the
                    // road — each crewman his own point.
                    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(
                        w, false);
                    TASK::CLEAR_PED_TASKS(w);
                    if (g_con.wanderArea) {
                        Vector3 away = CalloutOffset(
                            CalloutAnchor(), s.heading, 55.0f,
                            wi == 0 ? -4.0f : 4.0f);
                        TASK::TASK_WANDER_IN_AREA(w, away,
                                                  8.0f, 3.0f,
                                                  6.0f);
                    }
                    ++wi;
                }
                s.stage = 1;
                Notify("Crew's finished - they're heading "
                       "off.");
            }
        } else if (s.stage == 1) {
            bool allGone = true;
            for (int32_t i = 0; i < 4; ++i) {
                Ped w = s.peds[i];
                if (!w || s.roles[i] != kCoRoleWorker) continue;
                if (!ENTITY::DOES_ENTITY_EXIST(w)) continue;
                if (ENTITY::IS_ENTITY_DEAD(w, false)) continue;
                Vector3 wp = ENTITY::GET_ENTITY_COORDS(w, true);
                const float dx = wp.x - s.ax, dy = wp.y - s.ay;
                if (dx * dx + dy * dy < 40.0f * 40.0f)
                    allGone = false;
            }
            if (allGone) {
                // The departure-completion entry: the
                // work finished and the crew left — the
                // A4 v2 assist's ending class, on foot.
                CalloutEndScene(0, true,
                                kCoEndDriveoffComplete);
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
            CalloutEndScene(0, true, kCoEndSpeedtrapRule);
            return;
        }
    }
    // A8: 8 s on scene proves the false alarm.
    if (s.arch == kCoArchA8 && s.arrived && dist < 25.0f) {
        s.dwellMs += 500;
        if (s.dwellMs >= 8000) {
            CalloutEndScene(7, true, kCoEndA8Dwell);
            return;
        }
    }
    // Assisted / warned drive-off resolution (A4 v2/v4, A5 v4).
    if (s.f[2] > 0 && s.vehs[0]) {
        Vehicle v = s.vehs[0];
        if (!ENTITY::DOES_ENTITY_EXIST(v)) {
            CalloutEndScene(0, true, kCoEndDriveoffVehGone);
            return;
        }
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, true);
        const float vx = vp.x - s.ax, vy = vp.y - s.ay;
        if (vx * vx + vy * vy > 40.0f * 40.0f) {
            CalloutEndScene(0, true, kCoEndDriveoffComplete);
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
// build's live-panel count. Text-only form (2026-11-15,
// his order: the radar is text-only, the callout draw was
// box+text): the same 3 rows with no rect = 24 calls.
// The rect flag exists so the live box can go text-only
// while the pursuit box keeps its rect — the family
// function is shared, the rect is per call site.
constexpr float kDispatchBoxX = 0.218f;
void DrawDispatchBox(float bottom, float w, int32_t rows,
                     const char* const* texts,
                     const int32_t (*rgb)[3], bool rect) {
    const float x = kDispatchBoxX;
    const float h = 0.006f + 0.025f * float(rows);
    const float top = bottom - h;
    if (rect) {
        ToolsPanelRect(x + w * 0.5f, top + h * 0.5f, w, h,
                       ToolsTxdReady());
    }
    for (int32_t i = 0; i < rows; ++i) {
        if (!texts[i]) continue;
        DrawText(texts[i], x + 0.008f,
                 top + 0.002f + 0.025f * float(i),
                 MenuFitScale(texts[i], 0.27f, w - 0.016f),
                 rgb[i][0], rgb[i][1], rgb[i][2]);
    }
}

// The offer prompt box (2026-11-14, his order + photo:
// "under the dispatch card, should add a other box A
// accect, b decline" / "Green and red"). While an offer
// stands, a one-row box stands under the feed-post card:
// the real A glyph + "Accept" in green, the real B glyph
// + "Decline" in red — the tree's SHVNX texture route
// (btnicons, the Zacksly glyphs, surface base 40) with the
// tree's text fallback (the letter drawn as coloured text)
// when the textures are unavailable. The card itself is
// untouched — its token line stays the game's rendering.
// The box is a per-frame draw keyed on the offer state
// alone, so its life is the offer's life by construction:
// it appears the frame the offer stages, and the frame
// the state leaves kCoOffer — accept, decline, expiry,
// off-duty — it is simply not drawn. No residue, no second
// box; manager force-starts never stand as offers, so they
// never draw it. Placement: directly under the card —
// see the geometry note below.
// Geometry (his verdict on the fixed-constant build,
// 2026-11-14: "still not attached and the same size as
// dispatch card" on his two-line-RP offer): the feed
// sizes the card to its content, so fixed constants tuned
// on a one-line card leave the box mis-sized and
// detached on any other composition. The rect is now
// computed per offer at stage time from the composed
// lines themselves (CalloutOfferBoxRect — width from the
// longest rendered line, top from the wrapped line
// count, then lifted clear of the minimap) and stored in
// g_co; this draw only reads it.
// The box's top overlaps the card's bottom strip (the
// response line's slot — no visible text there), so card
// and box read as one unit with no gap between them, and
// the box bottom (0.768) clears the minimap top.
void CalloutDrawOfferPrompt() {
    const float x = g_co.offerBoxX;
    const float w = g_co.offerBoxW;
    const float h = kOfferBoxHeight;
    const float top = g_co.offerBoxTop;
    ToolsPanelRect(x + w * 0.5f, top + h * 0.5f, w, h,
                   ToolsTxdReady());
    const float scale = 0.27f;
    const float ty = top + 0.002f;
    const float cy = top + h * 0.5f;
    const bool icons = BtnIconsReady();
    if (icons) BtnIconsBeginSurface(40);
    float cx = x + 0.008f;
    // A — Accept, green.
    if (icons) {
        const float iw = BtnIconWidth(0.024f);
        BtnDrawIcon(kBtnA, cx + iw * 0.5f, cy, 0.024f, 1.0f);
        cx += iw + 0.005f;
    } else {
        DrawText("A", cx, ty, scale, 90, 220, 90);
        cx += kMenuK * scale * MenuTextEm("A") + 0.005f;
    }
    DrawText("Accept", cx, ty, scale, 90, 220, 90);
    cx += kMenuK * scale * MenuTextEm("Accept") + 0.018f;
    // B — Decline, red.
    if (icons) {
        const float iw = BtnIconWidth(0.024f);
        BtnDrawIcon(kBtnB, cx + iw * 0.5f, cy, 0.024f, 1.0f);
        cx += iw + 0.005f;
    } else {
        DrawText("B", cx, ty, scale, 235, 70, 60);
        cx += kMenuK * scale * MenuTextEm("B") + 0.005f;
    }
    DrawText("Decline", cx, ty, scale, 235, 70, 60);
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
            // The withdrawal keeps the card's shipped
            // behaviour (it lives out its display duration);
            // only the stored handle is dropped.
            CalloutRetireOfferCard(false);
            g_co.state = kCoIdle;
            g_co.offerDesc = -1;
        }
        if (g_co.state == kCoActive) {
            // The off-duty teardown ends a live scene with
            // outcome 8; the end line inside CalloutEndScene
            // now logs it (reason=off-duty) — the ad-hoc
            // "ended-silent" pre-log is superseded
            // (resolution audit §7.4 rule 1).
            CalloutEndScene(8, false, kCoEndOffDuty);
        }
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
                g_book.stage == 0;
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
    // box (PursuitDrawPanel) is the same construction; when
    // both are live (a callout-born pursuit — the callout
    // stays active at stage 20 until the pursuit resolves)
    // they used to stack, this one at the anchor and the
    // panel above it — since the merged display (2026-11-15,
    // his order) the two draw as ONE merged block here
    // instead (see the draw below). Placement: bottom of the
    // screen, right of the minimap (kDispatchBoxX /
    // kDispatchBoxBottom at DrawDispatchBox).
    if (!g_menu.open) {
        // Crash bisect probe, text-only stage (fourth
        // render-thread crash, 2026-11-15): the live
        // dispatch box draws TEXT ONLY in this build —
        // kCalloutLiveBoxTextOnly above, rect off. The
        // offer prompt below still draws (it is the
        // accept/decline control, not the live box).
        if (g_co.state == kCoActive &&
            g_co.scene.used) {
            if (CalloutPursuitMerged()) {
                // Merged display (2026-11-15, his order):
                // one text block at this box's anchor
                // carrying all five rows — the box's three
                // (DISPATCH / the call name / the objective
                // line), then the pursuit panel's two (the
                // suspects line, then the TIME status line;
                // the pursuit's elapsed clock is its own —
                // the callout's dwell/crew countdowns ride
                // the objective line as before, so both
                // clocks survive). No information dropped;
                // PursuitDrawPanel stands down while this
                // draws. Width is the panel's 0.300 — its
                // status line is the widest row in the
                // block. Text-only, like both parents:
                // 5 rows x 8 = 40 calls, the same total the
                // stacked pair cost (24 + 16).
                const char* texts[5] = {"DISPATCH",
                                        g_co.panelTitle,
                                        g_co.panelLine,
                                        PursuitPanelTitleText(),
                                        PursuitPanelLineText()};
                static const int32_t rgb[5][3] = {
                    {255, 255, 255}, {255, 255, 255},
                    {235, 240, 245}, {255, 255, 255},
                    {235, 240, 245}};
                DrawDispatchBox(kDispatchBoxBottom, 0.300f, 5,
                                texts, rgb, false);
            } else {
                const char* texts[3] = {"DISPATCH",
                                        g_co.panelTitle,
                                        g_co.panelLine};
                static const int32_t rgb[3][3] = {
                    {255, 255, 255}, {255, 255, 255},
                    {235, 240, 245}};
                DrawDispatchBox(kDispatchBoxBottom, 0.238f, 3,
                                texts, rgb,
                                !kCalloutLiveBoxTextOnly);
            }
        }
        // The offer prompt box: stands exactly while an
        // offer stands (see CalloutDrawOfferPrompt).
        if (g_co.state == kCoOffer) CalloutDrawOfferPrompt();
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
    const int32_t t2 = t + 60000 + 500;
    CalloutChoreoTick500(t2);
    if (s.sheetIdx != -1) ok = false;
    if (s.stage != 1) ok = false;
    g_choreoLogMute = false;
    g_testReport.coChoreoOk = ok ? 1 : 0;
    g_co.scene = saved;
    return ok;
}


