// LSPDNX — Custody (post-arrest pipeline + transport).
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Custody section).
#include "core.h"
#include "menu.h"
#include "pullover.h"
#include "custody.h"

// ===========================================================================
// Custody (docs/CUSTODY-PREP.md / CUSTODY.md)
// ===========================================================================
// Everything AFTER the cuffs (Arrest Manager 2025 depth, adapted
// in the prep): secured -> moved -> seated/transported ->
// booked. The cuffing itself is LSPDFR's own architecture —
// the original's shipped recipe (the original's STP_ARREST):
// TASK_HANDS_UP + SET_ENABLE_HANDCUFFS + our own cuffed state
// in the list below. The native arrest task stays banned (it
// crashed the game on hardware, 2026-10-16); it is never
// called anywhere in this file.
//
// The 2026-10-19 custody page fix (CUSTODY.md) rebuilt how the
// states are MAINTAINED and PRESENTED: a task watchdog instead
// of the 2 s re-issue cadence (the detain arm pump), custody's
// exclusive ownership of its peds' tasks (S2), and a single
// presentation owner (S3) that lands a real cuffed state —
// LSPDFR's cuffs prop + the mp_arresting cuffed idle — plus a
// physical grab (attach) and the real follow task.
//
// Verbs live in the Ped menu family as their own page (14,
// next to Ped and Tests): Detain / Arrest put a ped in the
// list; Grab-Escort, Follow, Place in Vehicle move him;
// Release ends it without a record; Request Transport hands
// him to the C3 service machine; booking (C2) happens at a
// station dropoff — guard hand-over from the car, or the MRPD
// cells on foot — and writes the arrest into the person's
// durable CompuLite record (RecPerson.arrests) through the
// records backend above. No new keybinds: the dropoff and
// cells use the locker-room marker + D-pad Right prompt idiom,
// and the tackle rides the same press at sprint speed.

// ---------- custody natives (all verified in dev_ng first) ------------------
// SET_ENABLE_HANDCUFFS  (commands_ped.sch:4144) 0xa1b68dbb639cafd5
// TASK_HANDS_UP         (commands_task.sch:1162) 0x3598f95a00026dd8
// TASK_ENTER_VEHICLE    (commands_task.sch:1881) 0xb486640392ec50bb
// TASK_WARP_PED_INTO_VEHICLE (commands_task.sch:2239) 0x73a521eac1ef5c1b
// SET_PED_TO_RAGDOLL    (commands_ped.sch:5239) 0x33021f68edb8f06e
// SET_PED_CAN_RAGDOLL   (commands_ped.sch:5297) 0xc252f409bde7a700
// DO_SCREEN_FADE_OUT    (commands_cam.sch)      0x859006db870314c5
// DO_SCREEN_FADE_IN     (commands_cam.sch)      0x5a7acd1cdf509b0d
// IS_SCREEN_FADED_OUT   (commands_cam.sch)      0xa829c9a2767ac8ef
// SET_BLIP_ROUTE        (commands_hud.sch:4897) 0xaad76b24a5282fdd
// SET_BLIP_FLASHES      (commands_hud.sch:4799) 0x9705014c37e60003
// ADD_RELATIONSHIP_GROUP (commands_ped.sch:4937) 0xd642e010a287adfd
// SET_RELATIONSHIP_BETWEEN_GROUPS (ped.sch:4922) 0x9972efada7a2a47d
// GET_PED_RELATIONSHIP_GROUP_HASH (ped.sch:4917) 0x6f8fb52f5d1d0b84
// CREATE_PED            (commands_ped.sch:3093) 0xa8d58c3aada2c41c
// SET_VEHICLE_FIXED     (commands_vehicle.sch:3228) 0x02443408423266f9
// SET_VEHICLE_DIRT_LEVEL (commands_vehicle.sch:1924) 0x2ec6505629d78cce
// FREEZE_ENTITY_POSITION (commands_entity.sch:657) 0x5c65dddc219b3aa5
// TASK_GO_TO_ENTITY     (commands_task.sch:1321) 0xc149e50fbb27dd70
// IS_PED_FLEEING        (commands_ped.sch:3927) 0x51b334b227ec8042
// TASK_TURN_PED_TO_FACE_ENTITY (task.sch:2351)  0x529d306014d3c29a
// --- the presentation set (2026-10-19 custody page fix) ---
// GET_IS_TASK_ACTIVE    (commands_task.sch:1770) 0x7f528e84564c4d10
// UPDATE_TASK_HANDS_UP_DURATION (task.sch:1167) 0x46a203feec0ecef4
// TASK_PLAY_ANIM        (commands_task.sch:1577) 0x49d97b076e3590ac
// REQUEST_ANIM_DICT     (commands_streaming.sch:102) 0x8fb472886552d737
// HAS_ANIM_DICT_LOADED  (commands_streaming.sch:107) 0x6f940c2636c076ad
// IS_ENTITY_PLAYING_ANIM (commands_entity.sch:452) 0xfcf559c8631abed7
// ATTACH_ENTITY_TO_ENTITY (commands_entity.sch:571) 0x9a97dc6dbc7b223d
// DETACH_ENTITY         (commands_entity.sch:652) 0xe6451c2f193342c7
// IS_ENTITY_ATTACHED_TO_ENTITY (entity.sch:397) 0x099cad293190f449
// TASK_FOLLOW_TO_OFFSET_OF_ENTITY (task.sch:1302) 0x6fce069e4940878c
// CREATE_OBJECT         (commands_object.sch:96) 0x0e536d72ab30f4c8
// DELETE_OBJECT         (SDK natives.h, ENTITY)  0x4bda5afd88c085eb
// IS_PED_MALE           (commands_ped.sch:6764)  0xecf091d7e67ff7f2
// --- the transport reliability set (2026-10-20) ---
// GET_CLOSEST_VEHICLE_NODE_WITH_HEADING (path) 0x0fbea22dbe03ac23
// DELETE_PED            (commands_ped.sch)     0x05cb75c0837196f9
CustodyNatives g_cun;
void ProbeCustodyNatives() {
    if (g_cun.probed) return;
    g_cun.probed = true;
    g_cun.handcuffs = nativeIsAvailable(0xa1b68dbb639cafd5ULL);
    g_cun.handsUp = nativeIsAvailable(0x3598f95a00026dd8ULL);
    g_cun.enterVeh = nativeIsAvailable(0xb486640392ec50bbULL);
    g_cun.warpIn = nativeIsAvailable(0x73a521eac1ef5c1bULL);
    g_cun.ragdoll = nativeIsAvailable(0x33021f68edb8f06eULL);
    g_cun.canRagdoll = nativeIsAvailable(0xc252f409bde7a700ULL);
    g_cun.fadeOut = nativeIsAvailable(0x859006db870314c5ULL);
    g_cun.fadeIn = nativeIsAvailable(0x5a7acd1cdf509b0dULL);
    g_cun.fadedOut = nativeIsAvailable(0xa829c9a2767ac8efULL);
    g_cun.blipRoute = nativeIsAvailable(0xaad76b24a5282fddULL);
    g_cun.blipFlashes = nativeIsAvailable(0x9705014c37e60003ULL);
    g_cun.relAdd = nativeIsAvailable(0xd642e010a287adfdULL);
    g_cun.relBetween = nativeIsAvailable(0x9972efada7a2a47dULL);
    g_cun.relGet = nativeIsAvailable(0x6f8fb52f5d1d0b84ULL);
    g_cun.createPed = nativeIsAvailable(0xa8d58c3aada2c41cULL);
    g_cun.vehFixed = nativeIsAvailable(0x02443408423266f9ULL);
    g_cun.vehDirt = nativeIsAvailable(0x2ec6505629d78cceULL);
    g_cun.freeze = nativeIsAvailable(0x5c65dddc219b3aa5ULL);
    g_cun.goToEnt = nativeIsAvailable(0xc149e50fbb27dd70ULL);
    g_cun.fleeing = nativeIsAvailable(0x51b334b227ec8042ULL);
    g_cun.turnFace = nativeIsAvailable(0x529d306014d3c29aULL);
    g_cun.taskActive = nativeIsAvailable(0x7f528e84564c4d10ULL);
    g_cun.updHandsUp = nativeIsAvailable(0x46a203feec0ecef4ULL);
    g_cun.playAnim = nativeIsAvailable(0x49d97b076e3590acULL);
    g_cun.reqDict = nativeIsAvailable(0x8fb472886552d737ULL);
    g_cun.hasDict = nativeIsAvailable(0x6f940c2636c076adULL);
    g_cun.playingAnim = nativeIsAvailable(0xfcf559c8631abed7ULL);
    g_cun.attach = nativeIsAvailable(0x9a97dc6dbc7b223dULL);
    g_cun.detach = nativeIsAvailable(0xe6451c2f193342c7ULL);
    g_cun.attachedTo = nativeIsAvailable(0x099cad293190f449ULL);
    g_cun.followOffset = nativeIsAvailable(0x6fce069e4940878cULL);
    g_cun.createObj = nativeIsAvailable(0x0e536d72ab30f4c8ULL);
    g_cun.deleteObj = nativeIsAvailable(0x4bda5afd88c085ebULL);
    g_cun.pedMale = nativeIsAvailable(0xecf091d7e67ff7f2ULL);
    g_cun.nodeHead = nativeIsAvailable(0x0fbea22dbe03ac23ULL);
    g_cun.delPed = nativeIsAvailable(0x05cb75c0837196f9ULL);
}

// ---------- dropoff data ------------------------------------------------------
// Jail dropoffs are data we already hold: stations.xml carries
// a DropOffPosition for FIVE of the eleven stations (the other
// six define none — LSPDFR simply has no dropoff there, and
// none is invented). The Downtown point is Arrest Manager's
// own MRPD point as the prep records it (479.84, -1021.21,
// 27.59 — stations.xml's Downtown entry, 477/-1023/28.1, is
// the same yard's other corner). county = the sheriff
// stations (Sandy Shores, Paleto Bay): the transport unit is
// a sheriff van there, a city van elsewhere (PORTING_PLAN
// section 11d's defaults; both agencies' patrol loadouts
// carry agency.xml's RespondsAsTransport flag).
struct CustodyDropDef {
    float x, y, z;
    bool county;
};
constexpr CustodyDropDef kCustodyDrops[5] = {
    {535.22f, -28.05f, 70.89f, false},   // Vinewood (stations.xml)
    {479.84f, -1021.21f, 27.59f, false}, // Downtown / MRPD (prep)
    {1851.00f, 3711.92f, 33.17f, true},  // Sandy Shores (stations.xml)
    {-452.70f, 5998.00f, 31.40f, true},  // Paleto Bay (stations.xml)
    {-864.73f, -2363.62f, 13.43f, false}, // LSIA (stations.xml)
};
constexpr int32_t kCustodyDropCount = 5;
constexpr int32_t kCustodyMrpdDrop = 1; // index of the MRPD point
// The MRPD cells (prep / PORTING_PLAN section 11d): the
// walk-in booking point inside the MP-loaded interior.
constexpr float kCustodyCellsX = 464.44f;
constexpr float kCustodyCellsY = -1007.45f;
constexpr float kCustodyCellsZ = 25.56f;
constexpr float kCustodyCellsHeading = 355.84f;
// Transport units + the booking guard (JOAATs cross-checked
// against the tree's own model constants: towtruck/flatbed).
constexpr uint32_t kCustodyVanCity = 0x1B38E955u;    // "policet"
constexpr uint32_t kCustodyVanCounty = 0x72935408u;  // "sheriff2"
constexpr uint32_t kCustodyCopCity = 0x5E3DA4A4u;    // "s_m_y_cop_01"
constexpr uint32_t kCustodyCopCounty = 0xB144F9B9u;  // "s_m_y_sheriff_01"
constexpr uint32_t kCustodyGuardModel = 0x56C96FC6u; // "s_m_m_prisguard_01"
// The cuffed presentation's prop pair (LSPDFR 0.4.9's own
// TaskCuffed recipe, from the decompilation): male prisoners
// wear p_cs_cuffs_02_s, female prop_cs_cuffs_01 — JOAATs
// computed from the names and cross-checked against the
// decomp's literals.
constexpr uint32_t kCuffsPropMale = 0xB3A4937Du;   // "p_cs_cuffs_02_s"
constexpr uint32_t kCuffsPropFemale = 0x3FCA4571u; // "prop_cs_cuffs_01"
// CODE_TASK_HANDS_UP resolved BY NAME from dev_ng's CODE_TASK
// enum (commands_task.sch:144): the enumerator's value is 0.
// The cuffing anim dictionary (LSPDFR's mp_arresting set: the
// a_cuff/b_cuff pair + the cuffed "idle" hold).
constexpr const char* kCuffDict = "mp_arresting";
                                       // (the service pattern)
int32_t CustodyNearestDrop(float x, float y) {
    int32_t best = -1;
    float bestD = 3.4e38f;
    for (int32_t i = 0; i < kCustodyDropCount; ++i) {
        const float dx = x - kCustodyDrops[i].x;
        const float dy = y - kCustodyDrops[i].y;
        const float d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}
uint32_t CustodyTransportVehModel(int32_t dropIdx) {
    return (dropIdx >= 0 && dropIdx < kCustodyDropCount &&
            kCustodyDrops[dropIdx].county)
               ? kCustodyVanCounty
               : kCustodyVanCity;
}
uint32_t CustodyTransportDriverModel(int32_t dropIdx) {
    return (dropIdx >= 0 && dropIdx < kCustodyDropCount &&
            kCustodyDrops[dropIdx].county)
               ? kCustodyCopCounty
               : kCustodyCopCity;
}

// ---------- the arrested-ped list ---------------------------------------------
// Four slots (foundation sizing, the prep's number). An entry
// is the prisoner's whole custody truth: his state in the
// pipeline, the standing state movement verbs return him to
// (base: detained or arrested), his person-record link (the
// persona slot, resolved to a seed lazily — generation is
// deferred by PersonaEnsureSlot), the vehicle/seat while he
// is placed, the relationship group to give back on release,
// and the yellow flashing blip while he is held. Plain
// members, no initializers (the state rule): .bss zero =
// kCustFree.
// Presentation flags (CustodyEntry::pflags): the arrest leg's
// one-shot steps, each consumed exactly once per arrest.
constexpr int32_t kPresPairPlayed = 1;  // a_cuff/b_cuff issued
constexpr int32_t kPresPairChecked = 2; // pair verify logged
constexpr int32_t kPresPoseIssued = 4;  // cuffed idle issued
constexpr int32_t kPresPoseChecked = 8; // pose verify logged
constexpr int32_t kPresPropSettled = 16; // prop on, or given up
constexpr int32_t kGrabRetried = 32;    // grab re-attach spent
CustodyEntry g_custody[kCustodyCap];
constexpr float kCustodyRange = 3.0f;     // verb / opener range
constexpr float kCustodyHoldRange = 4.5f; // the open page's hold
constexpr int32_t kCustodyEnterMs = 6000; // place deadline -> warp
constexpr int32_t kCustodyScanMs = 500;   // supervision cadence
int32_t g_custodyScanAt = 0;
// The prisoner relationship group (Arrest Manager's rule:
// COP <-> suspect = Respect, so AI cops never attack a
// prisoner). The group is created once per session, lazily;
// both directions are set. dev_ng's RELATIONSHIP_TYPE:
// ACQUAINTANCE_TYPE_PED_RESPECT = 0.
constexpr int32_t kCustodyRespect = 0;
int32_t g_custodyRelGroup = 0;
bool g_custodyRelReady = false;
// Route to jail: one coord blip, owned by custody, raised
// while an arrested prisoner sits in the officer's vehicle.
Blip g_custodyRouteBlip = 0;
Vehicle g_custodyRouteVeh = 0;

int32_t CustodyFind(Ped ped) {
    if (!ped) return -1;
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree && g_custody[i].ped == ped)
            return i;
    return -1;
}
bool CustodyHasEntry(Ped ped) { return CustodyFind(ped) >= 0; }
// Custody owns its peds' tasks outright (S2, custody page fix
// 2026-10-19): the moving states AND the standing forms. The
// stop hold's stand-still refresh must not re-issue over a
// custody ped in ANY state — over a detained ped it killed the
// hands-up task on a second, unsynchronized 2 s cadence (the
// two loops pumping the arms against each other), and over an
// arrested ped it would kill the cuffed presentation.
bool CustodyPedBusy(Ped ped) {
    const int32_t i = CustodyFind(ped);
    if (i < 0) return false;
    const int32_t st = g_custody[i].state;
    return st == kCustDetained || st == kCustArrested ||
           st == kCustHeld || st == kCustFollow ||
           st == kCustEntering || st == kCustTackled;
}
// The grab's surviving record (the strand fix, 2026-10-20):
// the ped physically attached to the officer (the kCustHeld
// entry). The custody entry is the prisoner's state
// authority; since 2026-10-21 the interaction binding
// coexists with it (a claim never retires the binding), and
// ContactTick's custody resolution re-derives the binding
// FROM the entry for any state when none is live.
Ped CustodyHeldPed() {
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state == kCustHeld && g_custody[i].ped)
            return g_custody[i].ped;
    return 0;
}
// Resolve the entry's record link lazily: PersonaEnsureSlot
// defers generation to the core tick, so the seed (and gender)
// land a beat after the claim.
void CustodyEntryLink(CustodyEntry& e) {
    if (e.seed != 0 || e.personaSlot < 0 || e.personaSlot >= 16)
        return;
    const PersonaRec& p = g_core.personas[e.personaSlot];
    // G-06/07 Gate C (2026-10-28 gameplay audit): the slot
    // must be the ENTRY's own ped's record — the
    // StopCountStopped validation — so a recycled slot can
    // never copy another person's seed / gender into this
    // entry (the booking would write the wrong durable
    // record). A mismatch leaves the link unlanded, exactly
    // as an ungenerated persona does today: CustodyRecordReady
    // stays false and no booking starts.
    if (p.used && p.ready && p.seed != 0 && p.ped == e.ped) {
        e.seed = p.seed;
        e.gender = p.gender;
    }
}
void CustodyName(const CustodyEntry* e, Ped ped, StrBuf& out) {
    uint32_t seed = e ? e->seed : 0;
    int32_t gender = e ? e->gender : 0;
    if (seed == 0 && ped) {
        PersonaRec* p = FindPersona(ped);
        if (p && p->ready) {
            seed = p->seed;
            gender = p->gender;
        }
    }
    if (seed != 0) RecPersonName(seed, gender, out);
    else out.Add("Suspect");
}
void CustodyLog(const char* kind, const CustodyEntry* e, Ped ped) {
    StrBuf name;
    CustodyName(e, ped, name);
    char line[128];
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, 128, "custody ");
    LogCat(line, len, 128, kind);
    LogCat(line, len, 128, " name=");
    LogCat(line, len, 128, name.buf);
    LogCat(line, len, 128, " seed=");
    LogNum(line, len, 128,
           int32_t(e ? e->seed : 0));
    StopLogCp(line);
}
// The stand-still hold: tasks cleared, then the stand-still
// the stop hold also uses. In the presentation design (S3,
// below) this is the FALLBACK only — Detain's hands-up-probe
// miss, and an arrested ped whose cuffed pose could not be
// issued or verified. Detained peds are held by their hands-up
// task (a stand-still would replace it).
void CustodyStandStill(CustodyEntry& e) {
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(e.ped);
    if (g_sn.standStill) TASK::TASK_STAND_STILL(e.ped, 999999);
}

// ---------- the presentation owner (S3) ---------------------------------------
// One owner for how a custody ped LOOKS (custody page fix,
// 2026-10-19). The defect this replaces: SET_ENABLE_HANDCUFFS
// is a ragdoll-only flag (dev_ng commands_ped.sch:4144 —
// "whether hands should be cuffed when ragdolling"), so the
// old arrest never posed anyone; the 2 s cadence's clear +
// stand-still was the whole "cuffed state", a plain idle. The
// arrested presentation is now LSPDFR 0.4.9's own TaskCuffed
// recipe, mined from the decompilation: the handcuffs flag
// (kept, for ragdoll correctness) + the cuffs PROP attached
// to the ped (bone 18905, LSPDFR's offsets — the prop is
// task-independent, which is exactly why LSPDFR attaches it)
// + the mp_arresting "idle" cuffed pose. Application is
// driven by CustodyArrestLeg in the supervision cadence; the
// pair anim and the pose are first-use-verified there, with
// the verdicts in stations.txt (custody cuffpair / cuffed /
// cuffed-nopose / cuffprop-miss).
void CustodyDetachGrab(CustodyEntry& e) {
    if (e.state != kCustHeld) return;
    ProbeCustodyNatives();
    if (g_cun.detach && e.ped && ENTITY::DOES_ENTITY_EXIST(e.ped))
        ENTITY::DETACH_ENTITY(e.ped, true, true);
}
// The cuff decision (cuff round, 2026-10-19): the package is
// wanted exactly when the entry's cuffed flag stands. Arrest
// claims set it; the Cuff/Uncuff verb is the only mid-custody
// hand that changes it. (Before the round, "arrested base"
// was the proxy — which is why the verb could not exist: an
// uncuffed arrested ped would have been re-cuffed by the
// arrest leg on the next scan.)
bool CustodyCuffWanted(const CustodyEntry& e) { return e.cuffed != 0; }
// Verify the prop the entry believes it carries. The game
// can take an attached object without asking (the vehicle-
// entry class): the handle goes stale, and every maintenance
// point then "maintains" a prop that is not on him. A handle
// whose object is GONE is simply dropped (the create below
// re-lands it). A handle whose object exists but is no longer
// attached is deleted + dropped only when it is provably off
// him — left behind (> 1.5 m), or he is in a standing state
// where no seat/attach ambiguity exists — so a spurious
// unattached read inside a vehicle can never churn objects.
void CustodyPropVerify(CustodyEntry& e) {
    if (!e.cuffsProp) return;
    ProbeCustodyNatives();
    Object prop = e.cuffsProp;
    if (!ENTITY::DOES_ENTITY_EXIST(prop)) {
        e.cuffsProp = 0;
        e.pflags &= ~kPresPropSettled;
        return;
    }
    if (!e.ped || !ENTITY::DOES_ENTITY_EXIST(e.ped)) return;
    if (g_cun.attachedTo &&
        !ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(prop, e.ped)) {
        const bool standing = e.state == kCustDetained ||
                              e.state == kCustArrested;
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(e.ped, false);
        const Vector3 op = ENTITY::GET_ENTITY_COORDS(prop, false);
        if (standing || StopDist2D(pp, op) > 1.5f) {
            if (g_cun.detach) ENTITY::DETACH_ENTITY(prop, false, false);
            if (g_cun.deleteObj) ENTITY::DELETE_OBJECT(&prop);
            e.cuffsProp = 0;
            e.pflags &= ~kPresPropSettled;
        }
    }
}
// The cuffs prop: requested, created at the ped and attached
// with LSPDFR's verbatim recipe. Retried by the callers while
// unsettled (the model streams asynchronously); a probe miss
// settles it at once — the flag + pose still land.
void CustodyPropTry(CustodyEntry& e) {
    if (!CustodyCuffWanted(e) || !e.ped ||
        !ENTITY::DOES_ENTITY_EXIST(e.ped))
        return;
    ProbeCustodyNatives();
    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(e.ped, true);
    CustodyPropVerify(e);
    if (e.cuffsProp || (e.pflags & kPresPropSettled)) return;
    if (!g_cun.createObj || !g_cun.attach) {
        e.pflags |= kPresPropSettled;
        return;
    }
    CustodyEntryLink(e);
    const bool male =
        g_cun.pedMale ? PED::IS_PED_MALE(e.ped) : (e.gender == 0);
    const uint32_t model = male ? kCuffsPropMale : kCuffsPropFemale;
    STREAMING::REQUEST_MODEL(model);
    if (!STREAMING::HAS_MODEL_LOADED(model)) return;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(e.ped, false);
    const Object obj = OBJECT::CREATE_OBJECT(model, pp, false, false,
                                             false);
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
    if (!obj) {
        e.pflags |= kPresPropSettled;
        return;
    }
    ENTITY::ATTACH_ENTITY_TO_ENTITY(
        obj, e.ped, 18905, MakeVec(0.02f, 0.06f, 0.023f),
        MakeVec(-70.0f, 283.0f, 0.0f), false, false, false, false,
        kStopMarkerRotOrder, true, false);
    e.cuffsProp = obj;
    e.pflags |= kPresPropSettled;
}
// The cuffed idle: a looping TASK_PLAY_ANIM on mp_arresting's
// "idle" (dev_ng ANIMATION_FLAGS: AF_LOOPING = 1).
void CustodyPlayCuffIdle(CustodyEntry& e) {
    ProbeCustodyNatives();
    if (!g_cun.playAnim || !e.ped) return;
    if (g_cun.hasDict &&
        !STREAMING::HAS_ANIM_DICT_LOADED(kCuffDict)) {
        if (g_cun.reqDict) STREAMING::REQUEST_ANIM_DICT(kCuffDict);
        return;
    }
    TASK::TASK_PLAY_ANIM(e.ped, kCuffDict, "idle", 8.0f, -8.0f, -1,
                         1, 0.0f, false, 0, false);
    e.pflags |= kPresPoseIssued;
}
// Apply (or re-apply) the arrested presentation. Idempotent:
// the prop settles once, the flag is a write of the same value,
// and the pose is re-issued only by callers that mean it
// (CustodyToStanding after a movement state replaced the task,
// the arrest leg's package step). withPose = false in the
// movement states: a pose task would replace the follow task,
// and the prop — task-independent — is the presentation there.
void CustodyPresent(CustodyEntry& e, bool withPose) {
    if (!CustodyCuffWanted(e) || !e.ped) return;
    CustodyPropTry(e);
    if (withPose) CustodyPlayCuffIdle(e);
}
// Strip the cuffed package itself: prop detach + delete, the
// handcuffs flag (unless keepCuffs), the presentation fields.
// Shared by the terminal teardown (CustodyUnpresent, below)
// and the Cuff/Uncuff verb — the verb is the only MID-CUSTODY
// caller; it does not touch a grab attach, so an escorted
// suspect can be uncuffed without letting go of him.
// Deliberately not gated on the ped existing: a dead or deleted
// prisoner's prop is an independent entity and still dies here.
void CustodyStripCuffs(CustodyEntry& e, bool keepCuffs) {
    ProbeCustodyNatives();
    if (e.cuffsProp) {
        Object prop = e.cuffsProp;
        if (ENTITY::DOES_ENTITY_EXIST(prop)) {
            if (g_cun.detach) ENTITY::DETACH_ENTITY(prop, false, false);
            if (g_cun.deleteObj) ENTITY::DELETE_OBJECT(&prop);
        }
        e.cuffsProp = 0;
    }
    if (!keepCuffs && e.cuffed && g_cun.handcuffs &&
        e.ped && ENTITY::DOES_ENTITY_EXIST(e.ped))
        PED::SET_ENABLE_HANDCUFFS(e.ped, false);
    e.presented = 0;
    e.pairAt = 0;
    e.animAt = 0;
    e.pflags = 0;
    e.watch = 0;
}
// Tear the presentation down. EVERY custody exit routes through
// here (CustodyClearEntry, both releasePed values): the grab
// detach, then the package strip. keepCuffs mirrors the booking
// handoff: the handcuffs FLAG stays on a ped handed to the
// booking choreography — the prop does not; an LSPDNX-owned
// object never outlives its entry.
void CustodyUnpresent(CustodyEntry& e, bool keepCuffs) {
    CustodyDetachGrab(e);
    CustodyStripCuffs(e, keepCuffs);
}
// The grab: the suspect ATTACHED to the officer at his side —
// he moves with the officer by construction, no task involved.
// dev_ng's arg order (commands_entity.sch:571): the ped, the
// officer, bone 0, offset, rotation, detach-when-dead,
// detach-when-ragdoll, active collisions off, offset relative.
bool CustodyGrabAttach(CustodyEntry& e, Ped officer) {
    ProbeCustodyNatives();
    if (!g_cun.attach || !e.ped || !officer) return false;
    ENTITY::ATTACH_ENTITY_TO_ENTITY(
        e.ped, officer, 0, MakeVec(0.55f, 0.0f, 0.0f),
        MakeVec(0.0f, 0.0f, 0.0f), true, true, false, false,
        kStopMarkerRotOrder, true, false);
    return true;
}
// Claim a free slot for a ped and prep him the way StopBegin
// preps its driver (mission entity, keep-task, events blocked)
// plus the relationship move: his group is captured, then he
// is put in the prisoner group whose standing with COP is
// Respect. -1 when the list is full.
int32_t CustodyClaim(Ped ped, int32_t base) {
    int32_t slot = -1;
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state == kCustFree) { slot = i; break; }
    if (slot < 0) return -1;
    CustodyEntry& e = g_custody[slot];
    e.ped = ped;
    e.state = base;
    e.base = base;
    e.personaSlot = PersonaEnsureSlot(int32_t(ped));
    e.seed = 0;
    e.gender = 0;
    e.veh = 0;
    e.seat = -1;
    e.relGroup = 0;
    e.blip = 0;
    e.at = 0;
    e.holdAt = 0;
    e.cuffsProp = 0;
    e.presented = 0;
    e.cuffed = base == kCustArrested ? 1 : 0;
    e.pairAt = 0;
    e.animAt = 0;
    e.pflags = 0;
    e.watch = 0;
    CustodyEntryLink(e);
    ProbePhase2Natives();
    if (g_p2n.mission)
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, true, true);
    if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(ped, true);
    if (g_sn.blockEvents)
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, true);
    // The relationship move (probe-gated as a unit: any miss
    // leaves the ped in his own group, exactly as before).
    ProbeCustodyNatives();
    if (g_cun.relAdd && g_cun.relBetween && g_cun.relGet) {
        if (!g_custodyRelReady) {
            int32_t grp = 0;
            if (PED::ADD_RELATIONSHIP_GROUP("LSPDNX_PRIS", &grp) &&
                grp != 0) {
                g_custodyRelGroup = grp;
                g_custodyRelReady = true;
                PED::SET_RELATIONSHIP_BETWEEN_GROUPS(
                    kCustodyRespect, int32_t(kRelGroupCop),
                    g_custodyRelGroup);
                PED::SET_RELATIONSHIP_BETWEEN_GROUPS(
                    kCustodyRespect, g_custodyRelGroup,
                    int32_t(kRelGroupCop));
            }
        }
        if (g_custodyRelReady) {
            e.relGroup = PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped);
            PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped,
                                                 g_custodyRelGroup);
        }
    }
    return slot;
}
// End an entry. releasePed = the full Release-verb unwind
// (cuffs off, group restored, tasks cleared, entity handed
// back to the game). Booking clears with releasePed = false:
// the ped is handed to the booking choreography / transport
// machine, which owns his handle from there (his cuffs stay
// on — he is booked in them).
void CustodyClearEntry(int32_t idx, bool releasePed) {
    if (idx < 0 || idx >= kCustodyCap) return;
    CustodyEntry& e = g_custody[idx];
    if (e.state == kCustFree) return;
    const Ped ped = e.ped;
    const bool ok = ped && ENTITY::DOES_ENTITY_EXIST(ped);
    if (e.blip) StopRemoveBlip(e.blip);
    // The presentation teardown runs for BOTH forms (S3): the
    // booking handoff keeps the handcuffs flag on the ped
    // (keepCuffs), never the prop or a grab attach.
    CustodyUnpresent(e, /*keepCuffs=*/!releasePed);
    if (ok && releasePed) {
        ProbeCustodyNatives();
        if (e.relGroup != 0)
            PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, e.relGroup);
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(ped);
        if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(ped, false);
        if (g_sn.blockEvents)
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, false);
        if (g_sn.pedDone) {
            Ped d = ped;
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&d);
        }
    }
    e.ped = 0;
    e.state = kCustFree;
    e.base = 0;
    e.personaSlot = -1;
    e.seed = 0;
    e.gender = 0;
    e.veh = 0;
    e.seat = -1;
    e.relGroup = 0;
    e.blip = 0;
    e.at = 0;
    e.holdAt = 0;
    e.cuffsProp = 0;
    e.presented = 0;
    e.cuffed = 0;
    e.pairAt = 0;
    e.animAt = 0;
    e.pflags = 0;
    e.watch = 0;
}

// ---------- contexts ------------------------------------------------------------
// The Custody page's subject: the stop's ordered-out driver
// first (he is the ped menu's subject — custody verbs act on
// him from inside the stop), else the nearest custody ped
// within range of the officer. Every verb and row resolves
// through here, so the page always shows the ped it will act
// on.
Ped CustodySubjectPed(float range) {
    if (g_stop.phase == 2 && g_stop.orderedOut && g_stop.driver &&
        ENTITY::DOES_ENTITY_EXIST(g_stop.driver))
        return g_stop.driver;
    // The doctrine: a contact subject with no custody entry yet
    // is a custody subject beside him — Detain/Arrest claim
    // THIS ped through CustodyClaim, exactly as they claim the
    // stop's driver. (Since 2026-10-21 the claim no longer
    // retires the binding — the binding is the menu's view,
    // the entry the state authority; a read-only owned
    // subject is skipped here so a claim can never steal him
    // from his owning system.)
    if (g_contact.active && g_contact.ped &&
        ENTITY::DOES_ENTITY_EXIST(g_contact.ped) &&
        !ContactSubjectOwned() &&
        !CustodyHasEntry(g_contact.ped)) {
        Ped officer = 0;
        if (PlayerReady(officer)) {
            ProbePhase2Natives();
            if (g_p2n.inAnyVeh &&
                !PED::IS_PED_IN_ANY_VEHICLE(officer, false)) {
                const Vector3 pp =
                    ENTITY::GET_ENTITY_COORDS(officer, false);
                const Vector3 dp =
                    ENTITY::GET_ENTITY_COORDS(g_contact.ped, false);
                if (StopDist2D(pp, dp) <= range) return g_contact.ped;
            }
        }
    }
    Ped officer = 0;
    if (!PlayerReady(officer)) return 0;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return 0;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return 0;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officer, false);
    Ped best = 0;
    float bestD = range;
    for (int32_t i = 0; i < kCustodyCap; ++i) {
        const CustodyEntry& e = g_custody[i];
        if (e.state == kCustFree || !e.ped ||
            !ENTITY::DOES_ENTITY_EXIST(e.ped))
            continue;
        const Vector3 dp = ENTITY::GET_ENTITY_COORDS(e.ped, false);
        const float d = StopDist2D(pp, dp);
        if (d <= bestD) { bestD = d; best = e.ped; }
    }
    return best;
}
bool CustodyPageAvailable() {
    return CustodySubjectPed(kCustodyHoldRange) != 0;
}
// A verb's working context: the officer on foot, within verb
// range of the subject — Arrest Manager's "Get closer to the
// ped" is the refusal when this fails.
bool CustodyVerbContext(Ped subject, Ped& officerOut) {
    Ped officer = 0;
    if (!PlayerReady(officer)) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officer, false);
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(subject, false);
    officerOut = officer;
    return StopDist2D(pp, dp) <= kCustodyRange;
}
// The tackle context (C1): the officer sprinting (Arrest
// Manager's >= 5.3 m/s) with a fleeing ped inside 2 m. The
// flee test is IS_PED_FLEEING where the probe lands; without
// it the ped's own speed stands in (a ped running at >2.5 m/s
// next to a sprinting officer is the same picture).
bool CustodyTackleContext(Ped officer, Ped& tgtOut) {
    if (!g_core.onDuty || !officer) return false;
    ProbePhase2Natives();
    ProbeCompNatives();
    ProbeCustodyNatives();
    if (!g_p2n.inAnyVeh || !g_cn.closestPed) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return false;
    if (ENTITY::GET_ENTITY_SPEED(officer) < 5.3f) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officer, true);
    Ped near = 0;
    if (!PED::GET_CLOSEST_PED(pp, 3.0f, true, true, &near, false,
                              false, -1))
        return false;
    if (!near || near == officer) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(near) ||
        ENTITY::IS_ENTITY_DEAD(near, true))
        return false;
    if (CustodyHasEntry(near)) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(near, false)) return false;
    const Vector3 np = ENTITY::GET_ENTITY_COORDS(near, false);
    if (StopDist2D(pp, np) > 2.0f) return false;
    const bool fleeing =
        g_cun.fleeing ? PED::IS_PED_FLEEING(near)
                      : ENTITY::GET_ENTITY_SPEED(near) > 2.5f;
    if (!fleeing) return false;
    tgtOut = near;
    return true;
}
// DoorLock's yield: D-pad Right belongs to custody wherever a
// custody press could land — by a custody ped (the page
// opener), at sprint over a fleeing ped (the tackle), or at
// the MRPD cells point with a prisoner in reach.
bool CustodyHolds() {
    Ped officer = 0;
    if (!PlayerReady(officer)) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return false;
    if (CustodySubjectPed(kCustodyRange) != 0 &&
        !(g_stop.phase == 2 && g_stop.orderedOut))
        return true;
    Ped tgt = 0;
    if (CustodyTackleContext(officer, tgt)) return true;
    // The cells walk-in: officer at the MRPD cells point with
    // an arrested prisoner in reach of it — the press books,
    // it does not toggle the cell door. (The dropoff hand-over
    // needs no leg here: it is an in-vehicle press, and
    // DoorLock is on-foot only.)
    {
        const Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, false);
        const Vector3 cp =
            MakeVec(kCustodyCellsX, kCustodyCellsY, kCustodyCellsZ);
        if (Dist3(op, cp) <= 2.0f) {
            for (const auto& e : g_custody) {
                if (e.state == kCustFree || e.base != kCustArrested)
                    continue;
                if (e.state == kCustSeated ||
                    e.state == kCustEntering ||
                    e.state == kCustTransport)
                    continue;
                if (ENTITY::DOES_ENTITY_EXIST(e.ped) &&
                    Dist3(ENTITY::GET_ENTITY_COORDS(e.ped, false),
                          cp) <= 3.5f)
                    return true;
            }
        }
    }
    return false;
}

// ---------- booking (C2 core) ---------------------------------------------------
// The transport machine (C3, below) is declared here: the
// verbs and the page read it.
bool CustodyTransportBusy();
void CustodyTransportRequest(Ped subject);
void CustodyTransportTick(Ped officer, bool ready, int32_t now);
bool CustodyTransportCancellable();
void CustodyTransportCancel();
bool CustodyTransportSeated(int32_t i);

// Any charge case on file for a seed (pending or decided) —
// booking's charges prompt reads it: the prep's intake files
// "charges prompt from the computer's charge picker if not
// already filed", so a prisoner with no charge case is named
// at booking and the officer files from the computer (the
// picker's subjects include the persona pool's recent
// encounters, so a booked prisoner stays reachable there).
bool CustodyHasCharge(uint32_t seed) {
    if (seed == 0) return false;
    for (const auto& c : g_recCases)
        if (c.used && c.seed == seed && c.kind == 1) return true;
    return false;
}
// Booking can only write when the person's record exists (or
// can be created): the sequences check this BEFORE they start,
// so a prisoner is never handed over into a void. Creating the
// record early is harmless — it reads 0 arrests until the
// booking lands.
bool CustodyRecordReady(CustodyEntry& e) {
    CustodyEntryLink(e);
    if (e.seed == 0) return false;
    if (RecFind(e.seed) >= 0) return true;
    return RecEnsure(e.seed, e.gender) >= 0;
}
// The booking write itself, shared by all three modes (guard
// hand-over 0, cells 1, transport delivery 2): arrests + 1 on
// the durable record, the journal entry, the stations.txt
// line, the custody entry cleared (handoff form — the ped's
// handle belongs to the choreography/machine from here). The
// charges prompt posts after the clear, in the feed.
bool CustodyBookRecord(int32_t idx, int32_t mode) {
    if (idx < 0 || idx >= kCustodyCap) return false;
    CustodyEntry& e = g_custody[idx];
    if (e.state == kCustFree) return false;
    CustodyEntryLink(e);
    StrBuf name;
    CustodyName(&e, e.ped, name);
    const uint32_t seed = e.seed;
    bool wrote = false;
    int32_t arrests = 0;
    if (seed != 0) {
        int32_t slot = RecFind(seed);
        if (slot < 0) slot = RecEnsure(seed, e.gender);
        if (slot >= 0) {
            if (g_recPersons[slot].arrests < 255)
                ++g_recPersons[slot].arrests;
            arrests = g_recPersons[slot].arrests;
            RecPersonsSave();
            wrote = true;
        }
    }
    const bool charges = CustodyHasCharge(seed);
    // The journal entry and the "booked" feed below are gated
    // on wrote (slot obtained + save invoked): a booking the
    // record store refused is reported as not recorded, never
    // as booked.
    if (wrote) PushEvent(LxApi::EV_BOOKED, int32_t(seed), mode);
    {
        char line[128];
        int len = 0;
        line[0] = '\0';
        LogCat(line, len, 128, "custody booked name=");
        LogCat(line, len, 128, name.buf);
        LogCat(line, len, 128, mode == 0 ? " mode=guard"
                               : mode == 1 ? " mode=cells"
                                           : " mode=transport");
        LogCat(line, len, 128, " arrests=");
        LogNum(line, len, 128, arrests);
        LogCat(line, len, 128, wrote ? " wrote=1" : " wrote=0");
        LogCat(line, len, 128, charges ? " charges=1" : " charges=0");
        StopLogCp(line);
    }
    CustodyClearEntry(idx, false);
    if (wrote) {
        StrBuf feed;
        feed.Add(name.buf);
        feed.Add(" booked");
        Notify(feed.buf);
    } else {
        Notify("Booking not recorded.");
    }
    if (!charges && seed != 0) {
        StrBuf f2;
        f2.Add("No charges on file for ");
        f2.Add(name.buf);
        f2.Add(" - file charges from the computer");
        Notify(f2.buf);
    }
    RecSyncLog();
    return wrote;
}

// ---------- the C1 verbs ---------------------------------------------------------
void CustodyFeedName(const char* verb, const CustodyEntry* e,
                     Ped ped) {
    StrBuf name;
    CustodyName(e, ped, name);
    StrBuf feed;
    feed.Add(verb);
    feed.Add(name.buf);
    Notify(feed.buf);
}
void CustodyBlipOn(CustodyEntry& e) {
    if (e.blip) return;
    ProbeStopNatives();
    if (!g_sn.blipAdd) return;
    e.blip = HUD::ADD_BLIP_FOR_ENTITY(e.ped);
    if (!e.blip) return;
    BlipGraveyardForget(e.blip);
    if (g_sn.blipColour) HUD::SET_BLIP_COLOUR(e.blip, 5); // yellow
    ProbeCustodyNatives();
    if (g_cun.blipFlashes) HUD::SET_BLIP_FLASHES(e.blip, true);
}
void CustodyBlipOff(CustodyEntry& e) {
    if (e.blip) StopRemoveBlip(e.blip);
}
// Movement tasks. Escort (the go-to at the officer's side) is
// now only the grab's degradation when the attach probe misses
// (CustodyGrab says so in the feed when it lands there).
// Follow is the purpose-built follow task (dev_ng
// commands_task.sch:1302 — the port's spelling is
// TASK_FOLLOW_TO_OFFSET_OF_ENTITY): issued ONCE by the verb,
// trailing the officer at a 1.3 m rear offset continuously;
// the old go-to bursts (complete at 2 m, re-issue past 4 m)
// are the probe-miss fallback. Blend ratios are dev_ng's
// PEDMOVEBLENDRATIO constants (walk 1.0, run 2.0).
void CustodyEscortTask(CustodyEntry& e, Ped officer) {
    ProbeCustodyNatives();
    if (g_cun.goToEnt)
        TASK::TASK_GO_TO_ENTITY(e.ped, officer, -1, 1.2f, 1.0f,
                                2.0f, 0);
}
void CustodyFollowTask(CustodyEntry& e, Ped officer) {
    ProbeCustodyNatives();
    if (g_cun.followOffset)
        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(
            e.ped, officer, MakeVec(0.0f, -1.3f, 0.0f), 2.0f, -1,
            0.6f, true);
    else if (g_cun.goToEnt)
        TASK::TASK_GO_TO_ENTITY(e.ped, officer, -1, 2.0f, 2.0f,
                                2.0f, 0);
}
// Back to the standing form of his base state (grab released,
// follow stopped, officer drove off): the grab attach ends
// first, blip off, the watchdog count resets, and the base
// state's presentation is re-established — a detained ped's
// hands-up is re-issued by the S1 watchdog on the next pass
// (holdAt zeroed so the fallback beat lands at once), an
// arrested ped is re-presented here (S3: his movement task
// replaced the cuffed idle; the prop never left him).
// The ped's current task is cleared as part of the return
// (E-04): a movement task issued for the state being left —
// the follow task on Follow toggle-off / officer-enters-
// vehicle with an UNCUFFED arrested ped (the arrest leg
// early-returns on !cuffed, so no owner would ever revoke
// it), or the enter task in flight when Transport is
// cancelled / fails during Loading step 0 — must not
// survive ownerless into standing. The clear uses the
// tree's standing discipline (ProbeStopNatives' clearTasks
// gate, the CustodyStandStill / CustodyGrab shape) and runs
// BEFORE the cuffed re-presentation below, so the cuffed
// idle it issues is not cleared with the old task. Standing
// forms self-heal after the clear: a detained ped's hands-
// up is re-issued by the S1 watchdog (holdAt zeroed), a
// cuffed arrested ped is re-presented here and maintained
// by the arrest leg, an uncuffed arrested ped simply stands.
void CustodyToStanding(CustodyEntry& e) {
    CustodyDetachGrab(e);
    CustodyBlipOff(e);
    e.state = e.base;
    e.veh = 0;
    e.seat = -1;
    e.holdAt = 0;
    e.watch = 0;
    e.pflags &= ~kGrabRetried;
    ProbeStopNatives();
    if (g_sn.clearTasks && e.ped) TASK::CLEAR_PED_TASKS(e.ped);
    if (CustodyCuffWanted(e)) {
        CustodyPresent(e, true);
        if (e.pflags & kPresPoseIssued) e.presented = 1;
    }
}
// Detain: Stop The Ped's temporary hold, in Arrest Manager's
// list — hands up, no cuffs, no record. The only ways out are
// Release (nothing written) and Arrest (upgrades in place).
void CustodyDetain() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    const int32_t existing = CustodyFind(subject);
    if (existing >= 0) {
        Notify(g_custody[existing].base == kCustArrested
                   ? "Ped is already arrested"
                   : "Ped is already detained");
        return;
    }
    if (!g_core.onDuty) {
        Notify("Custody - on duty only");
        return;
    }
    Ped officer = 0;
    if (!CustodyVerbContext(subject, officer)) {
        Notify("Get closer to the ped");
        return;
    }
    const int32_t idx = CustodyClaim(subject, kCustDetained);
    if (idx < 0) {
        Notify("Custody full - release or book a prisoner");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    ProbeCustodyNatives();
    if (g_cun.handsUp)
        TASK::TASK_HANDS_UP(subject, -1, officer, -1, 0);
    else
        CustodyStandStill(e);
    PushEvent(LxApi::EV_ARRESTED, int32_t(subject), 0);
    CustodyFeedName("Detained ", &e, subject);
    CustodyLog("detain", &e, subject);
}
// The arrest tail, factored out verbatim (G-13): everything
// CustodyArrest does to an entry once the ped is claimable —
// the base upgrade, the cuff decision, the presentation
// beat, EV_ARRESTED, the feed and the log. CustodyArrest
// runs it after its gates; CustodyUpgradeArrest runs it on
// an existing detained entry, so every route lands the
// entry in exactly the same arrested state. The hands-up
// beat needs a real officer handle (CustodyArrest's verb
// context guarantees one; the claim sites pass theirs and
// skip the beat when they have none, like their own claim
// paths do).
void CustodyApplyArrest(CustodyEntry& e, Ped subject,
                        Ped officer) {
    e.base = kCustArrested;
    e.cuffed = 1;
    if (e.state == kCustDetained) e.state = kCustArrested;
    ProbeCustodyNatives();
    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(subject, true);
    if (e.state == kCustArrested) {
        if (g_cun.handsUp && officer)
            TASK::TASK_HANDS_UP(subject, 3000, officer, -1, 0);
        e.holdAt = 0; // the arrest leg takes it from the beat
    }
    PushEvent(LxApi::EV_ARRESTED, int32_t(subject), 1);
    CustodyFeedName("Arrested ", &e, subject);
    CustodyLog("arrest", &e, subject);
}
// The pure half of the upgrade decision, mirroring
// CustodyArrest's own existing-entry guard: an arrested
// base already stands (a tackled entry claims with the
// arrested base, so it lands here, not in Blocked); a
// detained entry in the transport / tackled bookkeeping
// refuses; any other detained entry upgrades.
int32_t CustodyArrestClassify(int32_t base, int32_t state) {
    if (base == kCustArrested) return kCustArrestAlready;
    if (state == kCustTransport || state == kCustTackled)
        return kCustArrestBlocked;
    return kCustArrestUpgraded;
}
// G-13: route an existing detained entry through
// CustodyArrest's upgrade. The claim sites (the callout
// Arrest verb, the pursuit claim, the pursuit tick's
// custody gate) call this instead of counting any entry
// as an arrest, so custody state and their conclusions
// can no longer disagree.
int32_t CustodyUpgradeArrest(Ped ped, Ped officer) {
    const int32_t idx = CustodyFind(ped);
    if (idx < 0) return kCustArrestNoEntry;
    CustodyEntry& e = g_custody[idx];
    const int32_t outcome = CustodyArrestClassify(e.base, e.state);
    if (outcome == kCustArrestUpgraded)
        CustodyApplyArrest(e, ped, officer);
    return outcome;
}
// Arrest: the original's shipped recipe opens it — hands up
// for the 3 s cuffing beat, the handcuffs flag set — and the
// supervision cadence's arrest leg (CustodyArrestLeg) completes
// it from there: the cuffing pair, then the S3 cuffed package
// (prop + pose). Because the leg keys on the entry's STATE,
// every arrest entry point lands cuffed the same way — this
// verb, tackle completion, CalloutArrestPed, PursuitClaim-
// Suspect. A detained ped upgrades in place (an escort in
// progress stays an escort; only his base changes).
void CustodyArrest() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    int32_t idx = CustodyFind(subject);
    if (idx >= 0) {
        const CustodyEntry& e0 = g_custody[idx];
        if (e0.base == kCustArrested ||
            e0.state == kCustTransport || e0.state == kCustTackled) {
            Notify("Ped is already arrested");
            return;
        }
    }
    if (!g_core.onDuty) {
        Notify("Custody - on duty only");
        return;
    }
    Ped officer = 0;
    if (!CustodyVerbContext(subject, officer)) {
        Notify("Get closer to the ped");
        return;
    }
    if (idx < 0) {
        idx = CustodyClaim(subject, kCustArrested);
        if (idx < 0) {
            Notify("Custody full - release or book a prisoner");
            return;
        }
    }
    CustodyApplyArrest(g_custody[idx], subject, officer);
}
// The shared refusal shape for the movement verbs.
bool CustodyMoveGate(Ped subject, CustodyEntry*& eOut,
                     int32_t& idxOut) {
    idxOut = CustodyFind(subject);
    if (idxOut < 0) {
        Notify("Not in custody - detain or arrest first");
        return false;
    }
    CustodyEntry& e = g_custody[idxOut];
    eOut = &e;
    if (e.state == kCustSeated || e.state == kCustEntering) {
        Notify("Remove ped from vehicle");
        return false;
    }
    if (e.state == kCustTransport) {
        Notify("Transport already pending");
        return false;
    }
    if (e.state == kCustTackled || e.state == kCustReleasing) {
        Notify("Ped unavailable");
        return false;
    }
    return true;
}
void CustodyGrab() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    CustodyEntry* e = nullptr;
    int32_t idx = -1;
    if (!CustodyMoveGate(subject, e, idx)) return;
    if (e->state == kCustHeld) {
        CustodyToStanding(*e); // release the grab
        return;
    }
    Ped officer = 0;
    if (!CustodyVerbContext(subject, officer)) {
        Notify("Get closer to the ped");
        return;
    }
    e->state = kCustHeld;
    CustodyBlipOn(*e);
    e->watch = 0;
    e->pflags &= ~kGrabRetried;
    // The attach owns him now: drop the standing task first
    // (a detained ped's hands-up, an arrested ped's cuffed
    // idle) so nothing fights the hold. CustodyToStanding
    // re-presents the base when the grab ends.
    ProbeStopNatives();
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(subject);
    if (!CustodyGrabAttach(*e, officer)) {
        // The attach probe missed: degrade to the shipped
        // escort task — and say so in the feed, never a silent
        // fake grab. The supervision Held leg keeps the escort
        // band for as long as the probe stays missed. The
        // package rides as prop + flag (the movement-state
        // idiom: a pose task would fight the escort task).
        if (CustodyCuffWanted(*e)) CustodyPresent(*e, false);
        Notify("Grab unavailable - escorting instead");
    } else if (CustodyCuffWanted(*e)) {
        // Grab keeps him cuffed (cuff round, his order): the
        // clear above dropped his standing task, the cuffed
        // idle included — the package re-asserts OVER the
        // attach, so an escorted suspect stays cuffed (prop +
        // pose), and the Held leg maintains both.
        CustodyPresent(*e, true);
        if (e->pflags & kPresPoseIssued) e->presented = 1;
    }
    CustodyLog("grab", e, subject);
}
void CustodyFollow() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    CustodyEntry* e = nullptr;
    int32_t idx = -1;
    if (!CustodyMoveGate(subject, e, idx)) return;
    if (e->state == kCustFollow) {
        CustodyToStanding(*e);
        return;
    }
    Ped officer = 0;
    if (!CustodyVerbContext(subject, officer)) {
        Notify("Get closer to the ped");
        return;
    }
    CustodyBlipOff(*e);
    e->state = kCustFollow;
    e->watch = 0;
    CustodyFollowTask(*e, officer);
    CustodyLog("follow", e, subject);
}
// Cuff / Uncuff (cuff round, 2026-10-19 — his order: "the
// only way he is uncuffed is if i do it myself"). One toggle
// verb on the entry's cuff decision. Cuff lands the decision
// at once: for a standing ped the arrest leg's machinery
// applies the package (the pair, then prop + pose) on the
// next scans — the leg's apply path, reset to run; in the
// movement states the presentation maintenance carries prop
// + flag and the pose lands when he stands. Cuffing an entry
// whose package already stands changes nothing (the apply
// path is idempotent). Uncuff is the ONLY mid-custody removal
// of the package: the strip (prop + flag + fields) — a grab
// attach is NOT ended by it, an escort continues uncuffed —
// and for a standing ped the pose is cleared to standing: a
// detained ped's hands-up is re-issued by the S1 watchdog, an
// arrested ped stands under the stand-still (and the arrest
// leg, gated on the decision, never re-cuffs him).
void CustodyCuffToggle() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    const int32_t idx = CustodyFind(subject);
    if (idx < 0) {
        Notify("Not in custody - detain or arrest first");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    if (e.state == kCustTackled || e.state == kCustReleasing ||
        e.state == kCustTransport) {
        Notify("Ped unavailable");
        return;
    }
    Ped officer = 0;
    if (!CustodyVerbContext(subject, officer)) {
        Notify("Get closer to the ped");
        return;
    }
    if (!e.cuffed) {
        e.cuffed = 1;
        if (e.state == kCustDetained || e.state == kCustArrested) {
            // Drop the standing hold (a detained ped's hands-
            // up) and rewind the leg, so the pair + package
            // run exactly as an arrest's do.
            ProbeStopNatives();
            if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(subject);
            e.presented = 0;
            e.pairAt = 0;
            e.animAt = 0;
            e.pflags = 0;
            e.holdAt = 0;
        } else {
            CustodyPresent(e, false);
        }
        CustodyFeedName("Cuffed ", &e, subject);
        CustodyLog("cuff", &e, subject);
        return;
    }
    CustodyStripCuffs(e, false);
    e.cuffed = 0;
    if (e.state == kCustDetained || e.state == kCustArrested) {
        ProbeStopNatives();
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(subject);
        if (e.base == kCustArrested) CustodyStandStill(e);
    }
    CustodyFeedName("Uncuffed ", &e, subject);
    CustodyLog("uncuff", &e, subject);
}
// Place in vehicle: the nearest car in reach of the PRISONER
// with a free rear seat (VS_BACK_LEFT 1, then VS_BACK_RIGHT
// 2 — dev_ng's VEHICLE_SEAT). The enter task walks him in;
// the supervision cadence confirms the seat, and the prep's
// warp fallback lands him at the deadline if the walk fails.
// Multiple prisoners fill both rear seats, one verb each.
void CustodyPlace() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    const int32_t idx = CustodyFind(subject);
    if (idx < 0) {
        Notify("Not in custody - detain or arrest first");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    if (e.state == kCustSeated) {
        Notify("Ped is already in a vehicle");
        return;
    }
    if (e.state == kCustEntering) {
        Notify("Ped is being moved");
        return;
    }
    if (e.state == kCustTransport) {
        Notify("Transport already pending");
        return;
    }
    if (e.state == kCustTackled || e.state == kCustReleasing) {
        Notify("Ped unavailable");
        return;
    }
    Ped officer = 0;
    if (!CustodyVerbContext(subject, officer)) {
        Notify("Get closer to the ped");
        return;
    }
    ProbeCompNatives();
    ProbePhase2Natives();
    if (!g_cn.closestVeh || !g_p2n.seatPed) {
        Notify("Place in vehicle unavailable");
        return;
    }
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(subject, false);
    Vehicle veh = VEHICLE::GET_CLOSEST_VEHICLE(dp, 4.5f, 0, 71);
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) {
        Notify("Place in vehicle - no vehicle in reach");
        return;
    }
    int32_t seat = -1;
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, 1, false) == 0)
        seat = 1;
    else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, 2, false) == 0)
        seat = 2;
    if (seat < 0) {
        Notify("No free rear seat");
        return;
    }
    CustodyDetachGrab(e); // placing a grabbed ped ends the grab
    CustodyBlipOff(e);
    e.veh = veh;
    e.seat = seat;
    e.state = kCustEntering;
    e.at = MISC::GET_GAME_TIMER() + kCustodyEnterMs;
    e.holdAt = e.at + kCustodyEnterMs; // hard deadline (supervision)
    ProbeCustodyNatives();
    if (g_cun.enterVeh) {
        TASK::TASK_ENTER_VEHICLE(subject, veh, -1, seat, 2.0f, 0,
                                 nullptr);
    } else if (g_cun.warpIn) {
        TASK::TASK_WARP_PED_INTO_VEHICLE(subject, veh, seat);
    } else {
        e.state = e.base;
        e.veh = 0;
        e.seat = -1;
        Notify("Place in vehicle unavailable");
        return;
    }
    CustodyLog("place", &e, subject);
}
// Release suspect: out of the car first if he is in one (the
// entry completes on the supervision cadence, in its
// kCustReleasing leg), then the full unwind — cuffs off,
// group restored, tasks cleared, entity handed back. Nothing
// is written to any record: a release is not a booking.
void CustodyRelease() {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return;
    const int32_t idx = CustodyFind(subject);
    if (idx < 0) {
        Notify("Ped is not in custody");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    if (e.state == kCustTransport) {
        Notify("Transport already pending");
        return;
    }
    if ((e.state == kCustSeated || e.state == kCustEntering) &&
        e.veh && ENTITY::DOES_ENTITY_EXIST(e.veh) &&
        g_sn.leaveVeh) {
        StrBuf name;
        CustodyName(&e, subject, name);
        TASK::TASK_LEAVE_VEHICLE(subject, e.veh, 0);
        e.state = kCustReleasing;
        e.at = MISC::GET_GAME_TIMER() + 5000;
        return;
    }
    StrBuf name;
    CustodyName(&e, subject, name);
    CustodyClearEntry(idx, true);
    StrBuf feed;
    feed.Add("Released ");
    feed.Add(name.buf);
    Notify(feed.buf);
    CustodyLog("release", nullptr, subject);
}

// ---------- the Custody page (page 14) ------------------------------------------
constexpr int32_t kCustodyMenuRows = 9;
// The Cancel Transport row (2026-10-20, transport reliability)
// is conditional, Dispatch-page style: it exists only while a
// transport job is live AND still cancellable for the page's
// subject (his entry committed, nobody loaded yet).
bool CustodyTransportCancelRowVisible() {
    if (!CustodyTransportCancellable()) return false;
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    if (!subject) return false;
    const int32_t idx = CustodyFind(subject);
    return idx >= 0 && g_custody[idx].state == kCustTransport;
}
int32_t CustodyMenuRowCount() {
    return kCustodyMenuRows +
           (CustodyTransportCancelRowVisible() ? 1 : 0);
}
const char* CustodyStateText(const CustodyEntry* e) {
    if (!e) return "Not in custody";
    switch (e->state) {
        case kCustDetained: return "Detained";
        case kCustArrested: return "Arrested";
        case kCustHeld: return "Held (escort)";
        case kCustFollow: return "Following";
        case kCustEntering: return "Entering vehicle";
        case kCustSeated: return "Seated";
        case kCustTransport: return "In transport";
        case kCustTackled: return "Tackled";
        case kCustReleasing: return "Released";
        default: return "In custody";
    }
}
void CustodyMenuRow(int32_t row, const char*& label, StrBuf& value) {
    const Ped subject = CustodySubjectPed(kCustodyHoldRange);
    const int32_t idx = subject ? CustodyFind(subject) : -1;
    const CustodyEntry* e = idx >= 0 ? &g_custody[idx] : nullptr;
    if (row == 9) {
        // The conditional row (rendered only while visible).
        label = "Cancel Transport";
        value.Add("Recall");
        return;
    }
    switch (row) {
        case 0: {
            label = "Subject";
            if (subject) {
                CustodyName(e, subject, value);
                value.Add(" - ");
                value.Add(CustodyStateText(e));
            } else {
                value.Add("-");
            }
            break;
        }
        case 1:
            label = "Detain";
            value.Add(e ? (e->base == kCustDetained ? "Detained"
                                                    : "Arrested")
                        : "Detain");
            break;
        case 2:
            label = "Arrest";
            value.Add(e && e->base == kCustArrested ? "Arrested"
                                                    : "Arrest");
            break;
        case 3:
            label = "Cuff / Uncuff";
            value.Add(e ? (e->cuffed ? "Cuffed" : "Uncuffed")
                        : "-");
            break;
        case 4:
            label = "Grab / Escort";
            value.Add(e && e->state == kCustHeld ? "Release grab"
                                                 : "Grab");
            break;
        case 5:
            label = "Follow";
            value.Add(e && e->state == kCustFollow ? "Stop following"
                                                   : "Follow");
            break;
        case 6:
            label = "Place in Vehicle";
            value.Add(e && e->state == kCustSeated ? "Seated"
                                                   : "Place");
            break;
        case 7:
            label = "Release Suspect";
            value.Add("Release");
            break;
        default:
            label = "Request Transport";
            value.Add(CustodyTransportBusy() ? "Pending" : "Call");
            break;
    }
}
void CustodyMenuActivateRow(int32_t row) {
    switch (row) {
        case 1: CustodyDetain(); break;
        case 2: CustodyArrest(); break;
        case 3: CustodyCuffToggle(); break;
        case 4: CustodyGrab(); break;
        case 5: CustodyFollow(); break;
        case 6: CustodyPlace(); break;
        case 7: CustodyRelease(); break;
        case 8: {
            const Ped subject = CustodySubjectPed(kCustodyHoldRange);
            if (subject) CustodyTransportRequest(subject);
            break;
        }
        case 9: CustodyTransportCancel(); break;
        default: break;
    }
}
void CustodyMenuFooter(StrBuf& out) {
    out.Add("Custody - booking at a station dropoff");
}

// ---------- booking contexts ------------------------------------------------------
// The Arrest Manager hand-over context: the officer driving,
// stopped (< 0.25 m/s), an arrested prisoner SEATED in his
// vehicle, within 4 m of a dropoff point. Returns the dropoff
// index and the entry, or -1.
int32_t CustodyDropoffContext(Ped officer, int32_t& idxOut) {
    idxOut = -1;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return -1;
    if (!PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return -1;
    const Vehicle ov = OfficerVehicle(officer);
    if (!ov) return -1;
    if (ENTITY::GET_ENTITY_SPEED(ov) >= 0.25f) return -1;
    const Vector3 vp = ENTITY::GET_ENTITY_COORDS(ov, false);
    const int32_t drop = CustodyNearestDrop(vp.x, vp.y);
    if (drop < 0) return -1;
    const CustodyDropDef& d = kCustodyDrops[drop];
    if (Dist3(vp, MakeVec(d.x, d.y, d.z)) > 4.0f) return -1;
    for (int32_t i = 0; i < kCustodyCap; ++i) {
        const CustodyEntry& e = g_custody[i];
        if (e.state == kCustSeated && e.base == kCustArrested &&
            e.veh == ov) {
            idxOut = i;
            return drop;
        }
    }
    return -1;
}
// The cells walk-in context: the officer on foot within 2 m of
// the MRPD cells point, an arrested prisoner on foot within
// 3.5 m of it. Returns the entry index, or -1.
int32_t CustodyCellsContext(Ped officer) {
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return -1;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return -1;
    const Vector3 cp =
        MakeVec(kCustodyCellsX, kCustodyCellsY, kCustodyCellsZ);
    const Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, false);
    if (Dist3(op, cp) > 2.0f) return -1;
    for (int32_t i = 0; i < kCustodyCap; ++i) {
        const CustodyEntry& e = g_custody[i];
        if (e.state == kCustFree || e.base != kCustArrested) continue;
        if (e.state == kCustSeated || e.state == kCustEntering ||
            e.state == kCustTransport)
            continue;
        if (ENTITY::DOES_ENTITY_EXIST(e.ped) &&
            Dist3(ENTITY::GET_ENTITY_COORDS(e.ped, false), cp) <= 3.5f)
            return i;
    }
    return -1;
}

// ---------- the booking sequence (C2) ----------------------------------------------
// One machine, two modes (guard hand-over 0, cells walk-in 1),
// in the screen-fade idiom: press -> record check -> fade out
// -> the placement lands under the black -> booking writes
// through CustodyBookRecord -> fade in. The record check runs
// BEFORE the fade, so a prisoner is never handed into a void.
// After a guard booking the pair stays at the dropoff (the
// guard in the prisoner's own relationship group, so nobody
// fights) until the officer leaves or a minute passes; a cells
// prisoner stays frozen in the cell until the officer leaves
// the area. Plain members, no initializers.
enum BookStage : int32_t {
    kBookIdle = 0,
    kBookFadeOut = 1,
    kBookHold = 2,
};
CustodyBooking g_book;

void CustodyBookGuardStart(int32_t idx, int32_t drop) {
    if (g_book.stage != kBookIdle) return;
    // A previous booked pair still live in its keeper window
    // (the idle cleanup leg zeroes these fields only when it
    // releases them) refuses a second booking: starting one
    // would overwrite the handles and orphan the pair (E-02).
    if (g_book.guard || g_book.prisoner) {
        Notify("Booking already in progress");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    if (!CustodyRecordReady(e)) {
        Notify("Booking unavailable - no record for this ped");
        return;
    }
    ProbeCustodyNatives();
    // No CustodyDetachGrab here (E-07): the guard context
    // requires a seated entry (kCustSeated) and DetachGrab
    // returns unless kCustHeld — the call could never fire
    // on this path. The live call stays in
    // CustodyBookCellsStart, whose context a Held entry can
    // satisfy.
    g_book.mode = 0;
    g_book.idx = idx;
    g_book.drop = drop;
    g_book.prisoner = e.ped;
    g_book.veh = e.veh;
    g_book.guard = 0;
    STREAMING::REQUEST_MODEL(kCustodyGuardModel);
    if (g_cun.fadeOut) CAMERA::DO_SCREEN_FADE_OUT(400);
    g_book.stage = kBookFadeOut;
    g_book.at = MISC::GET_GAME_TIMER() + 3500;
    CustodyLog("book-guard-start", &e, e.ped);
}
void CustodyBookCellsStart(int32_t idx) {
    if (g_book.stage != kBookIdle) return;
    // Same live-pair refusal as the guard start (E-02): this
    // start overwrites the same g_book pair fields.
    if (g_book.guard || g_book.prisoner) {
        Notify("Booking already in progress");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    if (!CustodyRecordReady(e)) {
        Notify("Booking unavailable - no record for this ped");
        return;
    }
    ProbeCustodyNatives();
    CustodyDetachGrab(e); // a booking start ends any grab
    g_book.mode = 1;
    g_book.idx = idx;
    g_book.drop = kCustodyMrpdDrop;
    g_book.prisoner = e.ped;
    g_book.veh = 0;
    g_book.guard = 0;
    if (g_cun.fadeOut) CAMERA::DO_SCREEN_FADE_OUT(400);
    g_book.stage = kBookFadeOut;
    g_book.at = MISC::GET_GAME_TIMER() + 3500;
    CustodyLog("book-cells-start", &e, e.ped);
}
// The placements, run under the black.
void CustodyBookGuardPlace() {
    const CustodyDropDef& d = kCustodyDrops[g_book.drop];
    const Ped prisoner = g_book.prisoner;
    ProbeStopNatives();
    ProbePhase2Natives();
    if (prisoner && ENTITY::DOES_ENTITY_EXIST(prisoner)) {
        ENTITY::SET_ENTITY_COORDS(prisoner, MakeVec(d.x, d.y, d.z),
                                  false, false, false, true);
        if (g_book.veh && ENTITY::DOES_ENTITY_EXIST(g_book.veh) &&
            g_sn.setHeading)
            ENTITY::SET_ENTITY_HEADING(
                prisoner, ENTITY::GET_ENTITY_HEADING(g_book.veh));
    }
    // The guard: the prison guard model, spawned beside the
    // prisoner and put in the prisoner's own group (Respect
    // both ways by the claim's setup) — a booking, not a fight.
    // If the model never streamed in, the hand-over degrades
    // to the prisoner placed alone; the booking still writes.
    if (g_cun.createPed &&
        STREAMING::HAS_MODEL_LOADED(kCustodyGuardModel)) {
        const Ped guard = PED::CREATE_PED(
            kCustodyPedType, kCustodyGuardModel,
            MakeVec(d.x + 1.2f, d.y, d.z), 0.0f, false, false);
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kCustodyGuardModel);
        if (guard) {
            g_book.guard = guard;
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(guard, true,
                                                     true);
            if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(guard, true);
            if (g_sn.blockEvents)
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(guard,
                                                          true);
            if (g_cun.relGet && prisoner &&
                ENTITY::DOES_ENTITY_EXIST(prisoner))
                PED::SET_PED_RELATIONSHIP_GROUP_HASH(
                    guard,
                    PED::GET_PED_RELATIONSHIP_GROUP_HASH(prisoner));
            if (g_cun.turnFace && prisoner)
                TASK::TASK_TURN_PED_TO_FACE_ENTITY(guard, prisoner,
                                                   -1);
        }
    }
    if (prisoner && ENTITY::DOES_ENTITY_EXIST(prisoner) &&
        g_book.guard && g_cun.turnFace)
        TASK::TASK_TURN_PED_TO_FACE_ENTITY(prisoner, g_book.guard,
                                           -1);
    // Arrest Manager's courtesy: the car comes back fixed and
    // washed.
    if (g_book.veh && ENTITY::DOES_ENTITY_EXIST(g_book.veh)) {
        if (g_cun.vehFixed) VEHICLE::SET_VEHICLE_FIXED(g_book.veh);
        if (g_cun.vehDirt)
            VEHICLE::SET_VEHICLE_DIRT_LEVEL(g_book.veh, 0.0f);
    }
    CustodyBookRecord(g_book.idx, 0);
    g_book.cleanAt = MISC::GET_GAME_TIMER() + 60000;
    g_book.stage = kBookHold;
    g_book.at = MISC::GET_GAME_TIMER() + 700;
}
void CustodyBookCellsPlace() {
    const Ped prisoner = g_book.prisoner;
    if (prisoner && ENTITY::DOES_ENTITY_EXIST(prisoner)) {
        ENTITY::SET_ENTITY_COORDS(
            prisoner,
            MakeVec(kCustodyCellsX, kCustodyCellsY, kCustodyCellsZ),
            false, false, false, true);
        ProbeStopNatives();
        if (g_sn.setHeading)
            ENTITY::SET_ENTITY_HEADING(prisoner, kCustodyCellsHeading);
        if (g_cun.freeze)
            ENTITY::FREEZE_ENTITY_POSITION(prisoner, true);
        // Remember him for the leave-the-area cleanup; the
        // ring's oldest is released (unfrozen, the game's) when
        // it wraps.
        Ped& slot = g_book.cellPeds[g_book.cellNext];
        if (slot && slot != prisoner &&
            ENTITY::DOES_ENTITY_EXIST(slot)) {
            if (g_cun.freeze)
                ENTITY::FREEZE_ENTITY_POSITION(slot, false);
            if (g_sn.pedDone) {
                Ped old = slot;
                ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&old);
            }
        }
        slot = prisoner;
        g_book.cellNext = (g_book.cellNext + 1) & 3;
    }
    // The ring owns the prisoner from here — the guard-pair
    // cleanup leg below must not see him.
    g_book.prisoner = 0;
    CustodyBookRecord(g_book.idx, 1);
    g_book.stage = kBookHold;
    g_book.at = MISC::GET_GAME_TIMER() + 700;
}
void CustodyBookTick(int32_t now) {
    if (g_book.stage == kBookFadeOut) {
        ProbeCustodyNatives();
        const bool faded =
            !g_cun.fadeOut ||
            (g_cun.fadedOut && CAMERA::IS_SCREEN_FADED_OUT()) ||
            now >= g_book.at;
        const bool modelOk =
            g_book.mode == 1 ||
            STREAMING::HAS_MODEL_LOADED(kCustodyGuardModel) ||
            now >= g_book.at;
        if (faded && modelOk) {
            if (g_book.mode == 0)
                CustodyBookGuardPlace();
            else
                CustodyBookCellsPlace();
        }
        return;
    }
    if (g_book.stage == kBookHold) {
        if (now >= g_book.at) {
            ProbeCustodyNatives();
            if (g_cun.fadeIn) CAMERA::DO_SCREEN_FADE_IN(400);
            g_book.stage = kBookIdle;
        }
        return;
    }
    // Idle: the booked pairs' cleanup. The guard + prisoner
    // stay at the dropoff until the officer is 120 m away or
    // the minute is up; cells prisoners stay frozen until the
    // officer leaves the MRPD area, then thaw and become the
    // game's.
    if (g_book.guard || g_book.prisoner) {
        Ped officer = 0;
        bool far = now >= g_book.cleanAt;
        if (!far && PlayerReady(officer)) {
            const CustodyDropDef& d = kCustodyDrops[g_book.drop];
            const Vector3 op =
                ENTITY::GET_ENTITY_COORDS(officer, false);
            far = Dist3(op, MakeVec(d.x, d.y, d.z)) > 120.0f;
        }
        if (far) {
            ProbeStopNatives();
            if (g_sn.pedDone) {
                if (g_book.guard &&
                    ENTITY::DOES_ENTITY_EXIST(g_book.guard)) {
                    Ped p = g_book.guard;
                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
                }
                if (g_book.prisoner &&
                    ENTITY::DOES_ENTITY_EXIST(g_book.prisoner)) {
                    Ped p = g_book.prisoner;
                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
                }
            }
            g_book.guard = 0;
            g_book.prisoner = 0;
            g_book.veh = 0;
        }
    }
    {
        const Vector3 cp =
            MakeVec(kCustodyCellsX, kCustodyCellsY, kCustodyCellsZ);
        Ped officer = 0;
        const bool haveOfficer = PlayerReady(officer);
        for (int32_t i = 0; i < 4; ++i) {
            Ped p = g_book.cellPeds[i];
            if (!p) continue;
            if (!ENTITY::DOES_ENTITY_EXIST(p)) {
                g_book.cellPeds[i] = 0;
                continue;
            }
            if (haveOfficer &&
                Dist3(ENTITY::GET_ENTITY_COORDS(officer, false),
                      cp) > 120.0f) {
                ProbeCustodyNatives();
                ProbeStopNatives();
                if (g_cun.freeze)
                    ENTITY::FREEZE_ENTITY_POSITION(p, false);
                if (g_sn.pedDone)
                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
                g_book.cellPeds[i] = 0;
            }
        }
    }
}
// Duty-off mid-sequence: fade back in and forget the sequence
// (the custody entries themselves are released by the caller).
// The guard is this machine's own ped, though: nobody else
// releases him, so hand him to the game here with the idle
// cleanup leg's own discipline before the handle is forgotten
// (J-02) — otherwise setting the stage to Idle strands him,
// because the cleanup leg only fires while a handle is live.
// The prisoner splits by stage: in FadeOut his custody entry
// still owns him and the caller's CustodyClearEntry releases
// him, so he is not touched here; by Hold the placement has
// run and CustodyBookRecord has already cleared that entry
// (handoff form), so the pair owns him exactly as it owns
// the guard and he is released the same way.
void CustodyBookTeardown() {
    if (g_book.stage == kBookIdle) return;
    const bool pairOwnsPrisoner = g_book.stage == kBookHold;
    ProbeCustodyNatives();
    if (g_cun.fadeIn) CAMERA::DO_SCREEN_FADE_IN(400);
    ProbeStopNatives();
    if (g_sn.pedDone) {
        if (g_book.guard && ENTITY::DOES_ENTITY_EXIST(g_book.guard)) {
            Ped p = g_book.guard;
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
        }
        if (pairOwnsPrisoner && g_book.prisoner &&
            ENTITY::DOES_ENTITY_EXIST(g_book.prisoner)) {
            Ped p = g_book.prisoner;
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
        }
    }
    g_book.stage = kBookIdle;
    g_book.guard = 0;
    g_book.prisoner = 0;
    g_book.veh = 0;
}

// ---------- prisoner transport (C3) -------------------------------------------------
// The service-vehicle pattern the tow/insurance machine proved
// on hardware, structured shared: a staged model load, a spawn
// behind the officer, a drive-in, a walk-up load with timeouts
// and warp fallbacks, a delivery drive, and a distance/cap
// release. THE SEAM: the coroner (a later pass) reuses this
// exact shape — only the payload (a body, not prisoners), the
// vehicle/driver models, and the delivery action differ.
// POLICET + city cop in the city, SHERIFF2 + sheriff in the
// county — the model follows the DELIVERY dropoff's county
// flag (both agencies' data carries RespondsAsTransport).
// Multi-load: a second arrested prisoner can be committed
// while the unit is still inbound or loading; he rides seat 2.
// Reliability + visibility (2026-10-20): the unit carries a
// blue entity blip from spawn to job end (the Backup dispatch
// treatment); dispatch posts ONE ETA line composed from the
// ACTUAL spawn distance at the enroute cruise speed; the
// enroute leg is watched on DISTANCE PROGRESS (18 s without
// >= 5 m of progress -> re-route closer, at most twice, then
// one fallback spawn at the scene's own road point); and a
// conditional Cancel Transport row on the Custody page
// recalls the unit while no prisoner has boarded yet.
enum PtxStage : int32_t {
    kPtxIdle = 0,
    kPtxLoad = 1,    // models streaming in
    kPtxEnroute = 2, // driving to the officer
    kPtxWalkup = 3,  // driver out, walking to the prisoner
    kPtxLoading = 4, // prisoners boarding
    kPtxReenter = 5, // driver getting back in
    kPtxToDrop = 6,  // driving to the dropoff
    kPtxDepart = 7,  // delivered; driving off with the prisoners
};
constexpr int32_t kPtxLoadMs = 5000;
constexpr int32_t kPtxWalkTimeoutMs = 20000;
// The enroute cruise: the speed the drive-in is tasked at,
// and the ETA line's stated basis (distance / this speed).
constexpr float kPtxEnrouteSpeed = 15.0f;
// Arrival watchdog (2026-10-20): the enroute leg is judged on
// distance progress, never on a bare elapsed timer — a unit
// closing distance through traffic never trips it, a unit
// wedged on this port's pathing does. Material progress = the
// best-so-far distance beaten by >= 5 m; the no-progress
// window is 18 s. At most 2 re-routes per job; the final
// fallback spawns at the vehicle node nearest the scene (and
// if that node lands beyond the 25 m radius, at the scene
// point itself). One more no-progress window after the
// fallback fails the call clean, as before.
constexpr int32_t kPtxWdWindowMs = 18000;
constexpr float kPtxWdProgressM = 5.0f;
constexpr int32_t kPtxMaxReroutes = 2;
constexpr float kPtxRerouteFrac = 0.45f;
constexpr float kPtxFallbackRadius = 25.0f;
constexpr int32_t kPtxEnterMs = 6000;
constexpr int32_t kPtxDropTimeoutMs = 90000;
constexpr int32_t kPtxDepartMs = 60000;
constexpr float kPtxSpawnBack = 85.0f;
constexpr float kPtxArriveDist = 9.0f;
constexpr float kPtxDropDist = 10.0f;
constexpr float kPtxDespawnDist = 120.0f;
CustodyTransport g_ptx;
bool CustodyTransportBusy() { return g_ptx.stage != kPtxIdle; }

// The unit's blip: the Backup dispatch treatment — an entity
// blip on the vehicle, colour 3 (blue), no sprite, no
// short-range call. It stands from the spawn that starts the
// job until the job's end funnels through ReleaseUnit (or the
// re-route despawn), so exactly one transport blip ever
// stands and none outlives the job.
void CustodyTransportBlipOn() {
    if (g_ptx.blip || !g_ptx.veh) return;
    ProbeStopNatives();
    if (!g_sn.blipAdd) return;
    g_ptx.blip = HUD::ADD_BLIP_FOR_ENTITY(g_ptx.veh);
    if (!g_ptx.blip) return;
    BlipGraveyardForget(g_ptx.blip);
    if (g_sn.blipColour) HUD::SET_BLIP_COLOUR(g_ptx.blip, 3);
}
void CustodyTransportBlipOff() {
    if (g_ptx.blip) StopRemoveBlip(g_ptx.blip);
}

void CustodyTransportReleaseUnit() {
    CustodyTransportBlipOff();
    ProbeStopNatives();
    if (g_ptx.driver && ENTITY::DOES_ENTITY_EXIST(g_ptx.driver) &&
        g_sn.pedDone) {
        Ped d = g_ptx.driver;
        ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&d);
    }
    if (g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh) &&
        g_sn.vehDone) {
        Vehicle v = g_ptx.veh;
        ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
    }
    g_ptx.driver = 0;
    g_ptx.veh = 0;
}
void CustodyTransportReset() {
    g_ptx.stage = kPtxIdle;
    g_ptx.at = 0;
    g_ptx.retried2 = 0;
    g_ptx.step = 0;
    g_ptx.veh = 0;
    g_ptx.driver = 0;
    g_ptx.vehModel = 0;
    g_ptx.drvModel = 0;
    g_ptx.drop = 0;
    g_ptx.count = 0;
    g_ptx.idx[0] = -1;
    g_ptx.idx[1] = -1;
    g_ptx.ped[0] = 0;
    g_ptx.ped[1] = 0;
    g_ptx.loading = 0;
    g_ptx.blip = 0;
    g_ptx.etaDone = 0;
    g_ptx.wdBest = 0.0f;
    g_ptx.wdAt = 0;
    g_ptx.reroutes = 0;
    g_ptx.wdFallback = 0;
    g_ptx.spawnX = 0.0f;
    g_ptx.spawnY = 0.0f;
    g_ptx.spawnZ = 0.0f;
    g_ptx.spawnH = 0.0f;
    g_ptx.spawnSet = 0;
}
// Fail clean: committed prisoners who are still ours go back
// to standing custody; the unit is released; nothing keeps
// ticking.
// G-05 (2026-10-28): the unwind must match physical reality.
// A fail can land with a prisoner already seated in the van —
// a later boarding failed, or the driver's re-entry did —
// and ToStanding alone is bookkeeping: it never takes him
// out of the vehicle. So a seated prisoner is first put
// beside the van, with the warp the kCustReleasing leg's
// deadline fallback uses (SET_ENTITY_COORDS at the unit's
// position, same tick, before the standing reset below), so
// no entry ever reads standing while its ped still sits in
// the released unit. A task-based exit cannot run here: the
// reset below kills the machine that would watch it, and
// ToStanding's own task clear would revoke the exit task
// before it executed. Prisoners still walking to the van
// need no extraction — their enter task is ToStanding's
// documented clear case. The driver is stood down with the
// Cancel path's block before the release — tasks cleared,
// keep-task and event blocking reset: he was spawned with
// both set (spawn, below), and ReleaseUnit alone hands him
// back with them standing on a possibly live drive task.
void CustodyTransportFail(bool silent) {
    if (g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh)) {
        const Vector3 vp =
            ENTITY::GET_ENTITY_COORDS(g_ptx.veh, false);
        for (int32_t i = 0; i < g_ptx.count; ++i) {
            const int32_t idx = g_ptx.idx[i];
            if (idx < 0 || idx >= kCustodyCap) continue;
            CustodyEntry& e = g_custody[idx];
            if (e.state == kCustTransport &&
                e.ped == g_ptx.ped[i] &&
                CustodyTransportSeated(i))
                ENTITY::SET_ENTITY_COORDS(
                    e.ped,
                    MakeVec(vp.x + 2.0f + 1.5f * float(i), vp.y,
                            vp.z),
                    false, false, false, true);
        }
    }
    for (int32_t i = 0; i < g_ptx.count; ++i) {
        const int32_t idx = g_ptx.idx[i];
        if (idx < 0 || idx >= kCustodyCap) continue;
        CustodyEntry& e = g_custody[idx];
        if (e.state == kCustTransport && e.ped == g_ptx.ped[i])
            CustodyToStanding(e);
    }
    if (g_ptx.driver &&
        ENTITY::DOES_ENTITY_EXIST(g_ptx.driver)) {
        ProbeStopNatives();
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(g_ptx.driver);
        if (g_sn.keepTask)
            PED::SET_PED_KEEP_TASK(g_ptx.driver, false);
        if (g_sn.blockEvents)
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_ptx.driver,
                                                      false);
    }
    CustodyTransportReleaseUnit();
    CustodyTransportReset();
    if (!silent) Notify("Transport unavailable");
}
// Re-route despawn: the stuck unit is OURS (spawned by this
// machine, only its driver aboard) — delete it outright so no
// wedged van is left standing at the scene (the tow handover
// deletes its taken car, callout cleanup its service
// vehicles, the same way). A probe miss on either delete
// falls back to the release discipline, so no handle is
// ever orphaned either way.
void CustodyTransportDespawnUnit() {
    CustodyTransportBlipOff();
    ProbeCustodyNatives();
    ProbePhase2Natives();
    if (g_ptx.driver && ENTITY::DOES_ENTITY_EXIST(g_ptx.driver) &&
        g_cun.delPed) {
        Ped p = g_ptx.driver;
        ENTITY::DELETE_PED(&p);
        g_ptx.driver = 0;
    }
    if (g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh) &&
        g_p2n.delVeh) {
        Vehicle v = g_ptx.veh;
        ENTITY::DELETE_VEHICLE(&v);
        g_ptx.veh = 0;
    }
    if (g_ptx.driver || g_ptx.veh) CustodyTransportReleaseUnit();
}
// A job is cancellable while the unit is still coming or
// loading AND no prisoner has boarded yet: Load / Enroute /
// Walkup always qualify; Loading qualifies only before the
// first boarder (loading index still 0 and no warp in
// flight — the machine's seated confirmations are the only
// boardings, and both advance the state past this shape).
// Once a prisoner is loaded the Cancel row hides and the
// job runs its course: the loaded leg is not cancellable.
bool CustodyTransportCancellable() {
    switch (g_ptx.stage) {
        case kPtxLoad:
        case kPtxEnroute:
        case kPtxWalkup: return g_ptx.count > 0;
        case kPtxLoading:
            return g_ptx.count > 0 && g_ptx.loading == 0 &&
                   g_ptx.step == 0;
        default: return false;
    }
}
// Cancel Transport (Custody page row 9): the job is recalled.
// Every committed prisoner returns to standing custody — the
// Fail path's entry handling, word for word; entries, cuff
// decisions and supervision are untouched. The unit leaves
// the dismissal way (BackupFreeUnit / the tow fail): the
// driver's tasks are cleared and both entities are handed
// back to the game, which despawns them at distance. The
// machine resets at once, so transport can be re-requested
// for the same entries immediately.
void CustodyTransportCancel() {
    if (!CustodyTransportCancellable()) return;
    const int32_t stage = g_ptx.stage;
    const int32_t firstIdx = g_ptx.count > 0 ? g_ptx.idx[0] : -1;
    const Ped firstPed = g_ptx.count > 0 ? g_ptx.ped[0] : 0;
    for (int32_t i = 0; i < g_ptx.count; ++i) {
        const int32_t idx = g_ptx.idx[i];
        if (idx < 0 || idx >= kCustodyCap) continue;
        CustodyEntry& e = g_custody[idx];
        if (e.state == kCustTransport && e.ped == g_ptx.ped[i])
            CustodyToStanding(e);
    }
    if (stage == kPtxLoad) {
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_ptx.vehModel);
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_ptx.drvModel);
    } else if (g_ptx.driver &&
               ENTITY::DOES_ENTITY_EXIST(g_ptx.driver)) {
        ProbeStopNatives();
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(g_ptx.driver);
        if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(g_ptx.driver, false);
        if (g_sn.blockEvents)
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_ptx.driver,
                                                      false);
    }
    CustodyTransportReleaseUnit();
    CustodyTransportReset();
    Notify("Transport cancelled");
    if (firstIdx >= 0 && firstIdx < kCustodyCap)
        CustodyLog("transport-cancel", &g_custody[firstIdx],
                   firstPed);
}
void CustodyTransportDrive(float x, float y, float z, float speed) {
    g_ptx.destX = x;
    g_ptx.destY = y;
    g_ptx.destZ = z;
    ProbeStopNatives();
    if (g_sn.driveToCoord && g_ptx.driver && g_ptx.veh)
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(
            g_ptx.driver, g_ptx.veh, MakeVec(x, y, z), speed, 0,
            int32_t(g_ptx.vehModel), kFollowFootFlags, 2.0f, 4.0f);
}
// The spawn point: 85 m behind the officer, on the ground —
// the service machine's shape, keyed to the officer (there is
// no stop car in this call).
bool CustodyTransportSpawnPoint(Ped officer, Vector3& out) {
    ProbeStopNatives();
    const Vector3 sp =
        g_sn.offset
            ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                  officer, MakeVec(0.0f, -kPtxSpawnBack, 0.0f))
            : ENTITY::GET_ENTITY_COORDS(officer, false);
    float gz = sp.z;
    if (g_sn.groundZ) {
        float t = 0.0f;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                MakeVec(sp.x, sp.y, sp.z + 5.0f), &t, false, false))
            gz = t;
    }
    out = MakeVec(sp.x, sp.y, gz);
    return true;
}
void CustodyTransportRequest(Ped subject) {
    ProbePhase2Natives();
    ProbeStopNatives();
    const int32_t idx = CustodyFind(subject);
    if (idx < 0) {
        Notify("Not in custody - detain or arrest first");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    if (e.state == kCustTransport) {
        Notify("Transport already pending");
        return;
    }
    if (e.base != kCustArrested) {
        Notify("Transport takes arrested prisoners - arrest first");
        return;
    }
    if (e.state == kCustSeated || e.state == kCustEntering) {
        Notify("Remove ped from vehicle");
        return;
    }
    if (e.state == kCustTackled || e.state == kCustReleasing) {
        Notify("Ped unavailable");
        return;
    }
    if (g_ptx.stage == kPtxReenter || g_ptx.stage == kPtxToDrop ||
        g_ptx.stage == kPtxDepart || g_ptx.count >= 2) {
        Notify("Transport already pending");
        return;
    }
    if (!CustodyRecordReady(e)) {
        Notify("Transport unavailable - no record for this ped");
        return;
    }
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    if (g_ptx.stage == kPtxIdle) {
        if (!g_p2n.createVeh || !g_sn.createPedIn) {
            Notify("Transport unavailable");
            return;
        }
        const Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, false);
        CustodyTransportReset();
        g_ptx.drop = CustodyNearestDrop(op.x, op.y);
        g_ptx.vehModel = CustodyTransportVehModel(g_ptx.drop);
        g_ptx.drvModel = CustodyTransportDriverModel(g_ptx.drop);
        g_ptx.stage = kPtxLoad;
        g_ptx.at = MISC::GET_GAME_TIMER() + kPtxLoadMs;
        STREAMING::REQUEST_MODEL(g_ptx.vehModel);
        STREAMING::REQUEST_MODEL(g_ptx.drvModel);
        // No feed line at request time: the dispatch
        // announcement is the ETA line, posted at spawn from
        // the ACTUAL spawn distance (reliability round).
    } else {
        Notify("Transport will take this prisoner too");
    }
    CustodyDetachGrab(e); // committing a grabbed ped ends the grab
    CustodyBlipOff(e);
    e.state = kCustTransport;
    g_ptx.idx[g_ptx.count] = idx;
    g_ptx.ped[g_ptx.count] = subject;
    ++g_ptx.count;
    CustodyLog("transport", &e, subject);
}
// One prisoner confirmed seated in the unit (either rear
// seat — the warp can land him in the free one)?
bool CustodyTransportSeated(int32_t i) {
    const Ped p = g_ptx.ped[i];
    if (!p || !g_ptx.veh) return false;
    ProbePhase2Natives();
    if (!g_p2n.seatPed) return false;
    return VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_ptx.veh, 1, false) ==
               p ||
           VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_ptx.veh, 2, false) ==
               p;
}
// Watchdog re-route: the stuck unit despawns and a fresh one
// spawns CLOSER through the staged load (the spawnSet point).
// The fraction re-route aims at 45% of the remaining distance
// out from the scene, snapped to the nearest vehicle node
// (the services' node query); the final fallback asks for
// the node nearest the scene itself, and if even that lands
// beyond the 25 m radius, spawns at the scene point on the
// ground. Prisoners, entries and supervision are never
// touched — only the unit is replaced, and the pickup flow
// resumes against the new unit.
void CustodyTransportReroute(Ped officer, bool ready, int32_t now,
                             bool fallback) {
    Notify("Transport re-routed");
    const int32_t idx0 = g_ptx.count > 0 ? g_ptx.idx[0] : -1;
    if (idx0 >= 0 && idx0 < kCustodyCap)
        CustodyLog("transport-reroute", &g_custody[idx0],
                   g_ptx.ped[0]);
    Vector3 scene;
    if (ready && officer && ENTITY::DOES_ENTITY_EXIST(officer))
        scene = ENTITY::GET_ENTITY_COORDS(officer, false);
    else
        scene = MakeVec(g_ptx.destX, g_ptx.destY, g_ptx.destZ);
    Vector3 cand = scene;
    if (!fallback && g_ptx.veh &&
        ENTITY::DOES_ENTITY_EXIST(g_ptx.veh)) {
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_ptx.veh, false);
        cand = MakeVec(scene.x + (vp.x - scene.x) * kPtxRerouteFrac,
                       scene.y + (vp.y - scene.y) * kPtxRerouteFrac,
                       scene.z);
    }
    Vector3 sp = cand;
    float sh = (ready && officer)
                   ? ENTITY::GET_ENTITY_HEADING(officer)
                   : 0.0f;
    bool have = false;
    ProbeCustodyNatives();
    if (g_cun.nodeHead) {
        Vector3 node;
        float nh = 0.0f;
        if (PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                cand, &node, &nh, 1, 3.0f, 0.0f)) {
            sp = node;
            sh = nh;
            have = true;
        }
    }
    if (have && fallback &&
        StopDist2D(sp, scene) > kPtxFallbackRadius)
        have = false; // the nearest road point is still too far
    if (!have) {
        const Vector3 base = fallback ? scene : cand;
        float gz = base.z;
        float t = 0.0f;
        ProbeStopNatives();
        if (g_sn.groundZ &&
            MISC::GET_GROUND_Z_FOR_3D_COORD(
                MakeVec(base.x, base.y, base.z + 5.0f), &t, false,
                false))
            gz = t;
        sp = MakeVec(base.x, base.y, gz);
    }
    CustodyTransportDespawnUnit();
    g_ptx.spawnX = sp.x;
    g_ptx.spawnY = sp.y;
    g_ptx.spawnZ = sp.z;
    g_ptx.spawnH = sh;
    g_ptx.spawnSet = 1;
    STREAMING::REQUEST_MODEL(g_ptx.vehModel);
    STREAMING::REQUEST_MODEL(g_ptx.drvModel);
    g_ptx.stage = kPtxLoad;
    g_ptx.at = now + kPtxLoadMs;
}
void CustodyTransportTick(Ped officer, bool ready, int32_t now) {
    if (g_ptx.stage == kPtxIdle) return;
    ProbeStopNatives();
    ProbePhase2Natives();
    // Committed-prisoner validation: an entry that died or was
    // cleared out from under the machine leaves the list; with
    // nobody left to carry, an inbound unit aborts.
    if (g_ptx.stage != kPtxDepart) {
        for (int32_t i = 0; i < g_ptx.count; ++i) {
            const int32_t idx = g_ptx.idx[i];
            const bool ok = idx >= 0 && idx < kCustodyCap &&
                            g_custody[idx].state == kCustTransport &&
                            g_custody[idx].ped == g_ptx.ped[i] &&
                            g_ptx.ped[i] &&
                            ENTITY::DOES_ENTITY_EXIST(g_ptx.ped[i]) &&
                            !ENTITY::IS_ENTITY_DEAD(g_ptx.ped[i], true);
            if (!ok) {
                // E-01 (2026-10-20): a prisoner who died or
                // vanished while still committed is CLEARED,
                // not merely compacted out — supervision's
                // transport branch continues before its
                // dead/gone clear, so without this his custody
                // slot and cuff prop leak until duty drop.
                // The guard mirrors the walk's own checks: only
                // clear when the entry is still kCustTransport
                // with the matching ped (an entry already
                // cleared or reused under this index is not
                // ours to clear). CustodyClearEntry strips the
                // cuff prop, removes the entry blip and zeroes
                // the slot, as on every other custody exit.
                if (idx >= 0 && idx < kCustodyCap &&
                    g_custody[idx].state == kCustTransport &&
                    g_custody[idx].ped == g_ptx.ped[i])
                    CustodyClearEntry(idx, false);
                // E-03 (2026-10-20): when the removed prisoner
                // IS the one the live sub-state describes, that
                // sub-state must not be inherited by the
                // prisoner who shifts into his slot. In Loading
                // (i == loading) step/at described the removed
                // boarder's enter/warp beat — reset to the
                // fresh enter window the Walkup->Loading
                // transition uses, so the shifted prisoner gets
                // his own enter task / warp ladder. In Walkup
                // the driver's go-to names ped[0] — reset step
                // and the walk timer so the go-to re-issues to
                // the new lead instead of walking to the
                // removed prisoner's position until the 20 s
                // timeout.
                if (g_ptx.stage == kPtxLoading &&
                    i == g_ptx.loading) {
                    g_ptx.step = 0;
                    g_ptx.at = now + kPtxEnterMs;
                } else if (g_ptx.stage == kPtxWalkup && i == 0) {
                    g_ptx.step = 0;
                    g_ptx.at = now;
                }
                for (int32_t j = i + 1; j < g_ptx.count; ++j) {
                    g_ptx.idx[j - 1] = g_ptx.idx[j];
                    g_ptx.ped[j - 1] = g_ptx.ped[j];
                }
                --g_ptx.count;
                if (g_ptx.loading > i && g_ptx.loading > 0)
                    --g_ptx.loading;
                --i;
            }
        }
        if (g_ptx.count == 0) {
            CustodyTransportFail(true);
            return;
        }
    }
    switch (g_ptx.stage) {
        case kPtxLoad: {
            if (!STREAMING::HAS_MODEL_LOADED(g_ptx.vehModel) ||
                !STREAMING::HAS_MODEL_LOADED(g_ptx.drvModel)) {
                if (now > g_ptx.at) {
                    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                        g_ptx.vehModel);
                    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                        g_ptx.drvModel);
                    CustodyTransportFail(false);
                }
                return;
            }
            if (!ready) return; // spawn when the player exists
            Vector3 sp;
            float spawnHeading =
                ENTITY::GET_ENTITY_HEADING(officer);
            if (g_ptx.spawnSet) {
                // A re-route replacement: the closer point the
                // watchdog picked, with its node heading.
                sp = MakeVec(g_ptx.spawnX, g_ptx.spawnY,
                             g_ptx.spawnZ);
                spawnHeading = g_ptx.spawnH;
                g_ptx.spawnSet = 0;
            } else {
                CustodyTransportSpawnPoint(officer, sp);
            }
            Vehicle nv = VEHICLE::CREATE_VEHICLE(
                g_ptx.vehModel, sp, spawnHeading, false, false,
                false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_ptx.vehModel);
            if (!nv) {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    g_ptx.drvModel);
                CustodyTransportFail(false);
                return;
            }
            g_ptx.veh = nv;
            if (g_p2n.groundVeh)
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(nv, 5.0f);
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(nv, true, true);
            const Ped drv = PED::CREATE_PED_INSIDE_VEHICLE(
                nv, kCustodyPedType, g_ptx.drvModel, -1, false,
                false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_ptx.drvModel);
            if (!drv) {
                CustodyTransportFail(false);
                return;
            }
            g_ptx.driver = drv;
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(drv, true, true);
            if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(drv, true);
            if (g_sn.blockEvents)
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(drv, true);
            const Vector3 op =
                ENTITY::GET_ENTITY_COORDS(officer, false);
            CustodyTransportDrive(op.x, op.y, op.z,
                                  kPtxEnrouteSpeed);
            CustodyTransportBlipOn();
            g_ptx.wdBest = StopDist2D(sp, op);
            g_ptx.wdAt = now;
            if (!g_ptx.etaDone) {
                // The dispatch line: unit + ACTUAL spawn
                // distance + ETA at the enroute cruise speed,
                // rounded to the nearest 5 s (5 s floor).
                g_ptx.etaDone = 1;
                const float dEta = StopDist2D(sp, op);
                StrBuf feed;
                feed.Add("Transport: ");
                feed.Add(VehicleModelName(g_ptx.vehModel));
                feed.Add(" en route - ");
                if (dEta < 1000.0f) {
                    feed.Num(int32_t(dEta + 0.5f));
                    feed.Add(" m");
                } else {
                    const int32_t km10 =
                        int32_t(dEta / 100.0f + 0.5f);
                    feed.Num(km10 / 10);
                    feed.Add(".");
                    feed.Num(km10 % 10);
                    feed.Add(" km");
                }
                int32_t eta =
                    int32_t(dEta / kPtxEnrouteSpeed / 5.0f + 0.5f) *
                    5;
                if (eta < 5) eta = 5;
                feed.Add(", ETA ~");
                feed.Num(eta);
                feed.Add("s");
                Notify(feed.buf);
            }
            g_ptx.stage = kPtxEnroute;
            g_ptx.at = now;
            return;
        }
        case kPtxEnroute: {
            const bool vehOk =
                g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh);
            const bool drvOk =
                g_ptx.driver && ENTITY::DOES_ENTITY_EXIST(g_ptx.driver);
            if (!vehOk || !drvOk) {
                CustodyTransportFail(false);
                return;
            }
            const Vector3 vp =
                ENTITY::GET_ENTITY_COORDS(g_ptx.veh, false);
            const float d = StopDist2D(
                vp, MakeVec(g_ptx.destX, g_ptx.destY, g_ptx.destZ));
            if (d <= kPtxArriveDist) {
                if (g_sn.fwdSpeed)
                    VEHICLE::SET_VEHICLE_FORWARD_SPEED(g_ptx.veh,
                                                       0.0f);
                if (g_sn.leaveVeh)
                    TASK::TASK_LEAVE_VEHICLE(g_ptx.driver, g_ptx.veh,
                                             0);
                g_ptx.stage = kPtxWalkup;
                g_ptx.step = 0;
                g_ptx.at = now;
            } else {
                // Arrival watchdog (2026-10-20): the leg is
                // judged on distance progress. Beating the
                // best-so-far by >= 5 m restarts the window —
                // traffic pauses that still close distance
                // never trip it. The old 45 s timer + teleport
                // retry is gone: it fired on a unit closing
                // distance slowly and never on the wedged one
                // until far too late.
                if (d < g_ptx.wdBest - kPtxWdProgressM) {
                    g_ptx.wdBest = d;
                    g_ptx.wdAt = now;
                } else if (now - g_ptx.wdAt >= kPtxWdWindowMs) {
                    if (g_ptx.reroutes < kPtxMaxReroutes) {
                        ++g_ptx.reroutes;
                        CustodyTransportReroute(officer, ready, now,
                                                false);
                    } else if (!g_ptx.wdFallback) {
                        g_ptx.wdFallback = 1;
                        CustodyTransportReroute(officer, ready, now,
                                                true);
                    } else {
                        CustodyTransportFail(false);
                    }
                }
            }
            return;
        }
        case kPtxWalkup: {
            const bool drvOk =
                g_ptx.driver && ENTITY::DOES_ENTITY_EXIST(g_ptx.driver);
            if (!drvOk) {
                CustodyTransportFail(false);
                return;
            }
            if (g_ptx.step == 0) {
                if (g_p2n.inAnyVeh &&
                    !PED::IS_PED_IN_ANY_VEHICLE(g_ptx.driver, false)) {
                    ProbeCustodyNatives();
                    if (g_cun.goToEnt && g_ptx.ped[0])
                        TASK::TASK_GO_TO_ENTITY(g_ptx.driver,
                                                g_ptx.ped[0], -1,
                                                1.2f, 1.0f, 2.0f, 0);
                    g_ptx.step = 1;
                }
            } else {
                const Ped lead = g_ptx.ped[g_ptx.loading];
                if (lead && ENTITY::DOES_ENTITY_EXIST(lead)) {
                    const float d = StopDist2D(
                        ENTITY::GET_ENTITY_COORDS(g_ptx.driver, false),
                        ENTITY::GET_ENTITY_COORDS(lead, false));
                    if (d <= 2.5f) {
                        g_ptx.stage = kPtxLoading;
                        g_ptx.step = 0;
                        g_ptx.at = now + kPtxEnterMs;
                        ProbeCustodyNatives();
                        if (g_cun.enterVeh)
                            TASK::TASK_ENTER_VEHICLE(
                                lead, g_ptx.veh, -1,
                                g_ptx.loading + 1, 2.0f, 0, nullptr);
                        else if (g_cun.warpIn)
                            TASK::TASK_WARP_PED_INTO_VEHICLE(
                                lead, g_ptx.veh, g_ptx.loading + 1);
                    }
                }
            }
            if (g_ptx.stage == kPtxWalkup &&
                now - g_ptx.at > kPtxWalkTimeoutMs) {
                // The walk failed; the boarding warp fallback
                // still completes the load.
                g_ptx.stage = kPtxLoading;
                g_ptx.step = 0;
                g_ptx.at = now + kPtxEnterMs;
            }
            return;
        }
        case kPtxLoading: {
            const int32_t i = g_ptx.loading;
            if (i >= g_ptx.count) {
                // All aboard: the driver gets back in.
                ProbeCustodyNatives();
                if (g_cun.enterVeh && g_ptx.driver)
                    TASK::TASK_ENTER_VEHICLE(g_ptx.driver, g_ptx.veh,
                                             -1, -1, 2.0f, 0, nullptr);
                else if (g_cun.warpIn && g_ptx.driver)
                    TASK::TASK_WARP_PED_INTO_VEHICLE(g_ptx.driver,
                                                     g_ptx.veh, -1);
                g_ptx.stage = kPtxReenter;
                g_ptx.step = 0;
                g_ptx.at = now + kPtxEnterMs;
                return;
            }
            if (CustodyTransportSeated(i)) {
                ++g_ptx.loading;
                g_ptx.step = 0;
                g_ptx.at = now + kPtxEnterMs;
                if (g_ptx.loading < g_ptx.count) {
                    const Ped next = g_ptx.ped[g_ptx.loading];
                    ProbeCustodyNatives();
                    if (g_cun.enterVeh && next)
                        TASK::TASK_ENTER_VEHICLE(
                            next, g_ptx.veh, -1, g_ptx.loading + 1,
                            2.0f, 0, nullptr);
                    else if (g_cun.warpIn && next)
                        TASK::TASK_WARP_PED_INTO_VEHICLE(
                            next, g_ptx.veh, g_ptx.loading + 1);
                }
                return;
            }
            if (now >= g_ptx.at) {
                // The prep's warp fallback (step 0 -> 1), then
                // one confirmation beat: a prisoner still not
                // seated after the warp fails the call clean.
                if (g_ptx.step == 0) {
                    ProbeCustodyNatives();
                    if (g_cun.warpIn && g_ptx.ped[i]) {
                        TASK::TASK_WARP_PED_INTO_VEHICLE(
                            g_ptx.ped[i], g_ptx.veh, i + 1);
                        g_ptx.step = 1;
                        g_ptx.at = now + 3000;
                    } else {
                        CustodyTransportFail(false);
                        return;
                    }
                } else {
                    CustodyTransportFail(false);
                    return;
                }
            }
            return;
        }
        case kPtxReenter: {
            const bool inVeh =
                g_ptx.driver && g_p2n.seatPed &&
                VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_ptx.veh, -1,
                                                 false) ==
                    g_ptx.driver;
            if (inVeh) {
                const CustodyDropDef& d = kCustodyDrops[g_ptx.drop];
                CustodyTransportDrive(d.x, d.y, d.z, 17.0f);
                g_ptx.stage = kPtxToDrop;
                g_ptx.at = now;
                return;
            }
            if (now >= g_ptx.at) {
                if (g_ptx.step == 0) {
                    ProbeCustodyNatives();
                    if (g_cun.warpIn && g_ptx.driver) {
                        TASK::TASK_WARP_PED_INTO_VEHICLE(
                            g_ptx.driver, g_ptx.veh, -1);
                        g_ptx.step = 1;
                        g_ptx.at = now + 3000;
                    } else {
                        CustodyTransportFail(false);
                    }
                } else {
                    CustodyTransportFail(false);
                }
            }
            return;
        }
        case kPtxToDrop: {
            const bool vehOk =
                g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh);
            if (!vehOk) {
                CustodyTransportFail(false);
                return;
            }
            const Vector3 vp =
                ENTITY::GET_ENTITY_COORDS(g_ptx.veh, false);
            const float d = StopDist2D(
                vp, MakeVec(g_ptx.destX, g_ptx.destY, g_ptx.destZ));
            if (d <= kPtxDropDist) {
                if (g_sn.fwdSpeed)
                    VEHICLE::SET_VEHICLE_FORWARD_SPEED(g_ptx.veh,
                                                       0.0f);
                // Delivery: every committed prisoner books
                // through the same write as a hand-over.
                const int32_t n = g_ptx.count;
                int32_t idxs[2];
                idxs[0] = g_ptx.idx[0];
                idxs[1] = g_ptx.idx[1];
                for (int32_t i = 0; i < n; ++i)
                    CustodyBookRecord(idxs[i], 2);
                g_ptx.count = 0;
                ProbeStopNatives();
                if (g_sn.driveWander && g_ptx.driver)
                    TASK::TASK_VEHICLE_DRIVE_WANDER(g_ptx.driver,
                                                    g_ptx.veh, 30.0f,
                                                    786469); // AVOIDCARS
                g_ptx.stage = kPtxDepart;
                g_ptx.at = now;
                return;
            }
            if (now - g_ptx.at > kPtxDropTimeoutMs) {
                if (!g_ptx.retried2) {
                    g_ptx.retried2 = 1;
                    const CustodyDropDef& dd =
                        kCustodyDrops[g_ptx.drop];
                    ENTITY::SET_ENTITY_COORDS(
                        g_ptx.veh,
                        MakeVec(dd.x + 25.0f, dd.y + 25.0f, dd.z + 1.0f),
                        false, false, false, true);
                    if (g_p2n.groundVeh)
                        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(
                            g_ptx.veh, 5.0f);
                    CustodyTransportDrive(dd.x, dd.y, dd.z, 17.0f);
                    g_ptx.at = now;
                } else {
                    // Stuck twice: deliver in place rather than
                    // strand prisoners in a van forever.
                    const int32_t n = g_ptx.count;
                    int32_t idxs[2];
                    idxs[0] = g_ptx.idx[0];
                    idxs[1] = g_ptx.idx[1];
                    for (int32_t i = 0; i < n; ++i)
                        CustodyBookRecord(idxs[i], 2);
                    g_ptx.count = 0;
                    g_ptx.stage = kPtxDepart;
                    g_ptx.at = now;
                }
            }
            return;
        }
        case kPtxDepart: {
            // The prisoners ride along (booked, the game's now);
            // release everything at distance or on the cap.
            const bool vehOk =
                g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh);
            if (!vehOk) {
                CustodyTransportReset();
                return;
            }
            float d = kPtxDespawnDist + 1.0f;
            if (ready) {
                const Vector3 pp =
                    ENTITY::GET_ENTITY_COORDS(officer, false);
                const Vector3 vp =
                    ENTITY::GET_ENTITY_COORDS(g_ptx.veh, false);
                d = StopDist2D(pp, vp);
            }
            if (d > kPtxDespawnDist || now - g_ptx.at > kPtxDepartMs) {
                ProbeStopNatives();
                if (g_sn.pedDone) {
                    for (int32_t i = 0; i < 2; ++i) {
                        Ped p = g_ptx.ped[i];
                        if (p && ENTITY::DOES_ENTITY_EXIST(p))
                            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
                    }
                }
                CustodyTransportReleaseUnit();
                CustodyTransportReset();
            }
            return;
        }
        default:
            return;
    }
}

// ---------- tackle (C1) --------------------------------------------------------------
// Arrest Manager's tackle: the press is D-pad Right in the
// tackle context (CustodyTackleContext: sprinting >= 5.3 m/s,
// fleeing ped inside 2 m). Both go down — the target longer —
// and the arrest completes in the supervision cadence when he
// is back up: cuffs on, journal posted, feed names him then
// (not before: a tackle that whiffed on a full list never
// claims).
void CustodyTackle(Ped target) {
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    const int32_t idx = CustodyClaim(target, kCustArrested);
    if (idx < 0) {
        Notify("Custody full - release or book a prisoner");
        return;
    }
    CustodyEntry& e = g_custody[idx];
    ProbeCustodyNatives();
    if (g_cun.canRagdoll) {
        PED::SET_PED_CAN_RAGDOLL(officer, true);
        PED::SET_PED_CAN_RAGDOLL(target, true);
    }
    if (g_cun.ragdoll) {
        PED::SET_PED_TO_RAGDOLL(target, 1200, 2000, 0, false, false,
                                false);
        PED::SET_PED_TO_RAGDOLL(officer, 800, 1400, 0, false, false,
                                false);
    }
    e.state = kCustTackled;
    e.at = MISC::GET_GAME_TIMER() + 2000;
    CustodyLog("tackle", &e, target);
}

// ---------- supervision ---------------------------------------------------------------
// The arrest completion leg (S3): runs on the cadence for a
// standing ARRESTED entry that is not yet presented. The 3 s
// hands-up beat the claim sites issued runs first — while the
// hands-up task is active the leg waits. Then the cuffing
// PAIR (officer a_cuff + suspect b_cuff, mp_arresting, played
// simultaneously; the officer only when on foot within ~2 m),
// then the cuffed PACKAGE (CustodyPresent: flag + prop +
// cuffed idle). The pair names are the inferred counterparts
// of the decompilation's verified a_uncuff/b_uncuff literals,
// so both the pair and the pose are FIRST-USE-VERIFIED here
// via IS_ENTITY_PLAYING_ANIM, with the verdicts logged to
// stations.txt (custody cuffpair / cuffpair-miss / cuffed /
// cuffed-nopose / cuffprop-miss). A failed pair or pose never
// blocks the package: the prop + flag land regardless, and a
// poseless arrest falls back to the old stand-still — logged,
// never claimed as a pose.
void CustodyArrestLeg(CustodyEntry& e, Ped officer, int32_t now) {
    const Ped ped = e.ped;
    ProbeCustodyNatives();
    // The cuff decision is the officer's (cuff round): an entry
    // he uncuffed is never re-cuffed by the leg on its own.
    if (!e.cuffed) return;
    if (e.presented) {
        // The one-shot pose verdict, on the scan after issue.
        if (!(e.pflags & kPresPoseChecked) &&
            (e.pflags & kPresPoseIssued)) {
            e.pflags |= kPresPoseChecked;
            const bool ok =
                g_cun.playingAnim &&
                ENTITY::IS_ENTITY_PLAYING_ANIM(ped, kCuffDict, "idle",
                                                3); // ANIM_DEFAULT
            if (ok) {
                CustodyLog("cuffed", &e, ped);
            } else {
                CustodyLog("cuffed-nopose", &e, ped);
                CustodyStandStill(e);
            }
        }
        // The prop retry (its model streams in late sometimes).
        if (!(e.pflags & kPresPropSettled)) {
            CustodyPropTry(e);
            if (!(e.pflags & kPresPropSettled) && e.animAt &&
                now - e.animAt > 10000) {
                e.pflags |= kPresPropSettled;
                CustodyLog("cuffprop-miss", &e, ped);
            }
        }
        return;
    }
    // The cuffing beat first: while the hands-up task lives,
    // the leg waits — the pair starts from a settled ped.
    if (g_cun.taskActive && g_cun.handsUp &&
        TASK::GET_IS_TASK_ACTIVE(ped, kCodeTaskHandsUp))
        return;
    if (e.animAt == 0) e.animAt = now;
    if (!(e.pflags & kPresPairPlayed) && g_cun.playAnim) {
        if (g_cun.reqDict) STREAMING::REQUEST_ANIM_DICT(kCuffDict);
        if (!g_cun.hasDict ||
            STREAMING::HAS_ANIM_DICT_LOADED(kCuffDict)) {
            TASK::TASK_PLAY_ANIM(ped, kCuffDict, "b_cuff", 8.0f,
                                 -8.0f, -1, 0, 0.0f, false, 0, false);
            ProbePhase2Natives();
            if (g_p2n.inAnyVeh &&
                !PED::IS_PED_IN_ANY_VEHICLE(officer, false) &&
                StopDist2D(ENTITY::GET_ENTITY_COORDS(officer, false),
                           ENTITY::GET_ENTITY_COORDS(ped, false)) <=
                    2.0f)
                TASK::TASK_PLAY_ANIM(officer, kCuffDict, "a_cuff",
                                     8.0f, -8.0f, -1, 0, 0.0f, false,
                                     0, false);
            e.pairAt = now;
            e.pflags |= kPresPairPlayed;
            return;
        }
        if (now - e.animAt <= 3000) return; // the dict is loading
        // The dict never loaded: the package lands without the
        // pair (and the pose attempt below reports its own miss).
    }
    if (e.pflags & kPresPairPlayed) {
        if (!(e.pflags & kPresPairChecked) && now >= e.pairAt + 400) {
            e.pflags |= kPresPairChecked;
            const bool ok =
                g_cun.playingAnim &&
                ENTITY::IS_ENTITY_PLAYING_ANIM(ped, kCuffDict, "b_cuff",
                                                3); // ANIM_DEFAULT
            CustodyLog(ok ? "cuffpair" : "cuffpair-miss", &e, ped);
        }
        if (now < e.pairAt + 1800) return; // let the pair finish
    }
    // The package: flag + prop + cuffed idle.
    CustodyPresent(e, true);
    e.presented = 1;
    if (!(e.pflags & kPresPoseIssued)) {
        // No pose could be issued (anim probe missed, or the
        // dict never loaded): the honest fallback — he stands
        // cuffed (prop + flag) under the old stand-still.
        e.pflags |= kPresPoseChecked;
        CustodyStandStill(e);
        CustodyLog("cuffed-nopose", &e, ped);
    }
}

// The custody cadence (kCustodyScanMs): validates the list,
// maintains the standing holds (S1 watchdog + the arrest leg),
// watches the movement states (attach / follow theft), confirms
// seatings, and completes the timed states (entering, tackled,
// releasing). The transport machine's entries are its own for
// TASKS — skipped below — but their cuffed presentation is
// still maintained here (cuff round).
void CustodySupervise(Ped officer, int32_t now) {
    ProbePhase2Natives();
    ProbeStopNatives();
    ProbeCustodyNatives();
    const Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, false);
    const bool officerInVeh =
        g_p2n.inAnyVeh && PED::IS_PED_IN_ANY_VEHICLE(officer, false);
    for (int32_t idx = 0; idx < kCustodyCap; ++idx) {
        CustodyEntry& e = g_custody[idx];
        if (e.state == kCustFree) continue;
        if (e.state == kCustTransport) {
            // The transport machine owns his tasks; the cuffed
            // presentation is still custody's (cuff round): the
            // package is maintained (prop verified + flag held)
            // while he rides, so a committed prisoner boards
            // and arrives cuffed.
            if (CustodyCuffWanted(e) && e.ped &&
                ENTITY::DOES_ENTITY_EXIST(e.ped))
                CustodyPresent(e, false);
            continue;
        }
        const Ped ped = e.ped;
        if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) ||
            ENTITY::IS_ENTITY_DEAD(ped, true)) {
            // Gone or dead: the bookkeeping clears, nothing is
            // written — a dead prisoner is not a booking.
            CustodyClearEntry(idx, false);
            continue;
        }
        switch (e.state) {
            case kCustDetained: {
                if (e.cuffed) {
                    // Cuffed by the Cuff verb (cuff round): the
                    // cuffed package is his hold now — the arrest
                    // leg's machinery applies and maintains it,
                    // and the hands-up watchdog below must not
                    // re-issue over the cuffed pose.
                    CustodyArrestLeg(e, officer, now);
                    break;
                }
                // S1 watchdog: the hands-up was issued ONCE at
                // Detain, duration -1 (infinite). Re-issue ONLY
                // when the task is actually gone — re-issuing a
                // live hands-up restarts its raise phase, which
                // was the arm pump (this cadence re-issued every
                // 2,000 ms, forever). While the task lives: zero
                // calls, zero restarts.
                if (g_cun.handsUp) {
                    if (g_cun.taskActive) {
                        if (!TASK::GET_IS_TASK_ACTIVE(
                                ped, kCodeTaskHandsUp))
                            TASK::TASK_HANDS_UP(ped, -1, officer, -1,
                                                0);
                    } else if (g_cun.updHandsUp) {
                        // The task-state probe missed: maintain by
                        // DURATION EXTENSION on the old 2 s beat —
                        // UPDATE_TASK_HANDS_UP_DURATION extends a
                        // live task without restarting it (dev_ng
                        // commands_task.sch:1167). A fresh stand
                        // (holdAt zeroed) issues once at 4 s.
                        if (e.holdAt == 0) {
                            TASK::TASK_HANDS_UP(ped, 4000, officer,
                                                -1, 0);
                            e.holdAt = now + 2000;
                        } else if (now >= e.holdAt) {
                            TASK::UPDATE_TASK_HANDS_UP_DURATION(
                                ped, 4000);
                            e.holdAt = now + 2000;
                        }
                    } else if (now >= e.holdAt) {
                        // Both probes missed: the shipped cadence.
                        TASK::TASK_HANDS_UP(ped, -1, officer, -1, 0);
                        e.holdAt = now + 2000;
                    }
                } else if (now >= e.holdAt) {
                    CustodyStandStill(e);
                    e.holdAt = now + 2000;
                }
                break;
            }
            case kCustArrested: {
                // No cadence calls at all: the arrest leg owns
                // the arrested presentation (S3).
                CustodyArrestLeg(e, officer, now);
                break;
            }
            case kCustHeld: {
                if (officerInVeh) {
                    CustodyToStanding(e);
                    break;
                }
                if (CustodyCuffWanted(e)) CustodyPresent(e, false);
                if (g_cun.attach && g_cun.attachedTo) {
                    // The attach watchdog: two consecutive scans
                    // unattached = the attach was lost (a task
                    // theft, a ragdoll the flags didn't cover) —
                    // re-attach ONCE, then stand him down rather
                    // than loop forever.
                    if (ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(ped,
                                                              officer)) {
                        e.watch = 0;
                        // The cuffed pose rides the attach
                        // (cuff round): if a task theft dropped
                        // it, re-issue — a grabbed suspect must
                        // not read as uncuffed.
                        if (CustodyCuffWanted(e) && e.presented &&
                            (e.pflags & kPresPoseIssued) &&
                            g_cun.playingAnim &&
                            !ENTITY::IS_ENTITY_PLAYING_ANIM(
                                ped, kCuffDict, "idle",
                                3)) // ANIM_DEFAULT
                            CustodyPlayCuffIdle(e);
                    } else if (++e.watch >= 2) {
                        e.watch = 0;
                        if (!(e.pflags & kGrabRetried)) {
                            e.pflags |= kGrabRetried;
                            CustodyGrabAttach(e, officer);
                        } else {
                            CustodyToStanding(e);
                        }
                    }
                } else {
                    // The attach probes missed at grab time: the
                    // escort degradation's band, as shipped.
                    const float d = StopDist2D(
                        op, ENTITY::GET_ENTITY_COORDS(ped, false));
                    if (d > 2.5f && now >= e.holdAt) {
                        CustodyEscortTask(e, officer);
                        e.holdAt = now + 1500;
                    }
                }
                break;
            }
            case kCustFollow: {
                if (officerInVeh) {
                    CustodyToStanding(e);
                    break;
                }
                if (CustodyCuffWanted(e)) CustodyPresent(e, false);
                if (g_cun.followOffset) {
                    // The follow task runs continuously; the
                    // watchdog re-issues only on TASK THEFT: the
                    // ped standing still AND left behind on two
                    // consecutive scans.
                    const float d = StopDist2D(
                        op, ENTITY::GET_ENTITY_COORDS(ped, false));
                    if (ENTITY::GET_ENTITY_SPEED(ped) < 0.1f &&
                        d > 3.0f) {
                        if (++e.watch >= 2) {
                            e.watch = 0;
                            CustodyFollowTask(e, officer);
                        }
                    } else {
                        e.watch = 0;
                    }
                } else {
                    // The probe-miss fallback: the shipped go-to
                    // bursts (re-issue past 4 m on the 1.5 s gate).
                    const float d = StopDist2D(
                        op, ENTITY::GET_ENTITY_COORDS(ped, false));
                    if (d > 4.0f && now >= e.holdAt) {
                        CustodyFollowTask(e, officer);
                        e.holdAt = now + 1500;
                    }
                }
                break;
            }
            case kCustEntering: {
                // The package rides the move (cuff round): prop
                // verified + flag held while he walks to the car.
                if (CustodyCuffWanted(e)) CustodyPresent(e, false);
                bool seated = false;
                if (e.veh && ENTITY::DOES_ENTITY_EXIST(e.veh) &&
                    g_p2n.seatPed) {
                    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(e.veh, 1,
                                                         false) == ped)
                        e.seat = 1, seated = true;
                    else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(
                                 e.veh, 2, false) == ped)
                        e.seat = 2, seated = true;
                }
                if (seated) {
                    e.state = kCustSeated;
                    CustodyLog("seated", &e, ped);
                    break;
                }
                if (!e.veh || !ENTITY::DOES_ENTITY_EXIST(e.veh)) {
                    CustodyToStanding(e);
                    break;
                }
                if (now >= e.at) {
                    if (now >= e.holdAt) {
                        // The warp fallback failed too: he goes
                        // back to standing custody by the car.
                        CustodyToStanding(e);
                        Notify("Could not place ped in vehicle");
                    } else {
                        // The prep's warp fallback.
                        if (g_cun.warpIn)
                            TASK::TASK_WARP_PED_INTO_VEHICLE(ped, e.veh,
                                                             e.seat);
                        e.at = now + 1500;
                    }
                }
                break;
            }
            case kCustSeated: {
                // Seated: the game's sit animation owns the
                // pose; the prop + flag are maintained (cuff
                // round) — a game-side detach on vehicle entry
                // is repaired by the verify inside the present.
                if (CustodyCuffWanted(e)) CustodyPresent(e, false);
                if (!e.veh || !ENTITY::DOES_ENTITY_EXIST(e.veh)) {
                    CustodyToStanding(e);
                    break;
                }
                if (g_p2n.inAnyVeh &&
                    !PED::IS_PED_IN_ANY_VEHICLE(ped, false))
                    CustodyToStanding(e);
                break;
            }
            case kCustTackled: {
                if (now >= e.at) {
                    e.state = kCustArrested;
                    if (g_cun.handcuffs)
                        PED::SET_ENABLE_HANDCUFFS(ped, true);
                    if (g_cun.handsUp)
                        TASK::TASK_HANDS_UP(ped, 3000, officer, -1, 0);
                    e.holdAt = 0;
                    PushEvent(LxApi::EV_ARRESTED, int32_t(ped), 1);
                    CustodyFeedName("Arrested ", &e, ped);
                    CustodyLog("tackle-complete", &e, ped);
                }
                break;
            }
            case kCustReleasing: {
                const bool out =
                    g_p2n.inAnyVeh &&
                    !PED::IS_PED_IN_ANY_VEHICLE(ped, false);
                if (out || now >= e.at) {
                    if (!out && e.veh &&
                        ENTITY::DOES_ENTITY_EXIST(e.veh)) {
                        // Still seated at the deadline: put him
                        // beside the car, then unwind.
                        const Vector3 vp =
                            ENTITY::GET_ENTITY_COORDS(e.veh, false);
                        ENTITY::SET_ENTITY_COORDS(
                            ped, MakeVec(vp.x + 2.0f, vp.y, vp.z),
                            false, false, false, true);
                    }
                    StrBuf name;
                    CustodyName(&e, ped, name);
                    CustodyClearEntry(idx, true);
                    StrBuf feed;
                    feed.Add("Released ");
                    feed.Add(name.buf);
                    Notify(feed.buf);
                    CustodyLog("release", nullptr, ped);
                }
                break;
            }
            default:
                break;
        }
    }
}

// ---------- route to jail ----------------------------------------------------------------
// Route to Jail (the prep's C1 verb): while an arrested
// prisoner rides in the officer's vehicle, a yellow GPS route
// blip stands at the nearest dropoff; inside 60 m the dropoff
// marker draws (the pillar + ring, in custody yellow). One
// blip, re-targeted as the nearest point changes. (The blip
// and vehicle globals are declared with the custody list.)
int32_t g_custodyRouteDrop;
void CustodyRouteTick(Ped officer) {
    int32_t wantDrop = -1;
    Vehicle routeVeh = 0;
    ProbePhase2Natives();
    if (g_p2n.inAnyVeh && PED::IS_PED_IN_ANY_VEHICLE(officer, false)) {
        const Vehicle ov = OfficerVehicle(officer);
        if (ov) {
            for (const auto& e : g_custody) {
                if (e.state == kCustSeated &&
                    e.base == kCustArrested && e.veh == ov) {
                    const Vector3 op =
                        ENTITY::GET_ENTITY_COORDS(officer, false);
                    wantDrop = CustodyNearestDrop(op.x, op.y);
                    routeVeh = ov;
                    break;
                }
            }
        }
    }
    if (wantDrop < 0) {
        if (g_custodyRouteBlip) StopRemoveBlip(g_custodyRouteBlip);
        g_custodyRouteDrop = -1;
        g_custodyRouteVeh = 0;
        return;
    }
    const CustodyDropDef& d = kCustodyDrops[wantDrop];
    ProbeStopNatives();
    if (!g_custodyRouteBlip) {
        if (!g_sn.blipCoord) return;
        g_custodyRouteBlip =
            HUD::ADD_BLIP_FOR_COORD(MakeVec(d.x, d.y, d.z));
        if (!g_custodyRouteBlip) return;
        // Same recycled-handle rule as the stop's blips: the
        // route blip's predecessor was removed through the
        // verified remover, so a stuck removal may have left
        // this very handle parked in the graveyard.
        BlipGraveyardForget(g_custodyRouteBlip);
        if (g_sn.blipColour)
            HUD::SET_BLIP_COLOUR(g_custodyRouteBlip, 5); // yellow
        ProbeCustodyNatives();
        if (g_cun.blipRoute)
            HUD::SET_BLIP_ROUTE(g_custodyRouteBlip, true);
        g_custodyRouteDrop = wantDrop;
        g_custodyRouteVeh = routeVeh;
    } else if (g_custodyRouteDrop != wantDrop ||
               g_custodyRouteVeh != routeVeh) {
        HUD::SET_BLIP_COORDS(g_custodyRouteBlip,
                             MakeVec(d.x, d.y, d.z));
        g_custodyRouteDrop = wantDrop;
        g_custodyRouteVeh = routeVeh;
    }
    const Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, false);
    if (Dist3(op, MakeVec(d.x, d.y, d.z)) <= 60.0f &&
        g_sn.drawMarker) {
        GRAPHICS::DRAW_MARKER(
            kMarkerPillarType, MakeVec(d.x, d.y, d.z),
            MakeVec(0.0f, 0.0f, 0.0f), MakeVec(0.0f, 0.0f, 0.0f),
            MakeVec(2.6f, 2.6f, 6.0f), 255, 215, 0, 110, false,
            false, kStopMarkerRotOrder, false, nullptr, nullptr,
            false);
        GRAPHICS::DRAW_MARKER(
            kMarkerRingType, MakeVec(d.x, d.y, d.z + 0.05f),
            MakeVec(0.0f, 0.0f, 0.0f), MakeVec(0.0f, 0.0f, 0.0f),
            MakeVec(3.0f, 3.0f, 1.0f), 255, 215, 0, 170, false,
            false, kStopMarkerRotOrder, false, nullptr, nullptr,
            false);
    }
}

// ---------- prompts + presses --------------------------------------------------------------
void CustodyPrompt(const char* text) {
    ProbeStopNatives();
    CornerHintPost(text);
}
// The custody tick: cleanup legs always run (booked pairs age
// out even across a duty change); off duty, custody itself
// unwinds completely — entries released, transport aborted,
// booking sequence faded back in — because the civilian
// restore must not strand mission peds. On duty: the machines,
// the supervision cadence, the route, and the prompt/press
// surfaces (booking hand-over, cells, tackle).
void CustodyTick() {
    Ped officer = 0;
    const bool ready = PlayerReady(officer);
    const int32_t now = MISC::GET_GAME_TIMER();
    if (ready) CustodyBookTick(now);
    if (!ready) {
        // No live officer handle (death, a transition): nothing
        // else can run — but a grabbed ped must not stay attached
        // to a corpse or a stale handle. Sweep the grabs and
        // stand those entries down (CustodyToStanding detaches).
        for (int32_t i = 0; i < kCustodyCap; ++i)
            if (g_custody[i].state == kCustHeld)
                CustodyToStanding(g_custody[i]);
        return;
    }
    if (!g_core.onDuty) {
        bool any = CustodyTransportBusy() ||
                   g_book.stage != kBookIdle ||
                   g_custodyRouteBlip != 0;
        for (const auto& e : g_custody)
            if (e.state != kCustFree) any = true;
        if (any) {
            CustodyBookTeardown();
            if (CustodyTransportBusy()) CustodyTransportFail(true);
            for (int32_t i = 0; i < kCustodyCap; ++i)
                CustodyClearEntry(i, true);
            if (g_custodyRouteBlip) StopRemoveBlip(g_custodyRouteBlip);
            g_custodyRouteDrop = -1;
            g_custodyRouteVeh = 0;
        }
        return;
    }
    CustodyTransportTick(officer, ready, now);
    if (now >= g_custodyScanAt) {
        g_custodyScanAt = now + kCustodyScanMs;
        CustodySupervise(officer, now);
    }
    CustodyRouteTick(officer);
    // Booking prompts + presses (D-pad Right; the menu and the
    // stop contexts own the press ahead of these).
    if (g_book.stage == kBookIdle && !g_menu.open) {
        int32_t bIdx = -1;
        const int32_t drop = CustodyDropoffContext(officer, bIdx);
        if (drop >= 0) {
            CustodyPrompt(
                "~INPUT_FRONTEND_RIGHT~ Hand prisoner to the guard");
            if (StopPadJust(kCtrlRight))
                CustodyBookGuardStart(bIdx, drop);
            return;
        }
        const int32_t cIdx = CustodyCellsContext(officer);
        if (cIdx >= 0) {
            CustodyPrompt("~INPUT_FRONTEND_RIGHT~ Book prisoner");
            if (StopPadJust(kCtrlRight) && !StopPedHolds() &&
                !StopWalkupHolds())
                CustodyBookCellsStart(cIdx);
            return;
        }
    }
    // The tackle press.
    if (!g_menu.open && StopPadJust(kCtrlRight) &&
        !StopPedHolds() && !StopWalkupHolds()) {
        Ped tgt = 0;
        if (CustodyTackleContext(officer, tgt)) CustodyTackle(tgt);
    }
}

// ---------- self-tests (PHASE8) --------------------------------------------------------------
// Pure table/roundtrip checks, run by the boot self-test
// (stage 3) and counted there. The dropoff table: exactly the
// five stations.xml points, MRPD exact (the prep's Arrest
// Manager point), county flags on the two sheriff stations,
// and the nearest-point math landing on its own points. The
// model choice: city pair at MRPD, county pair at the sheriff
// dropoffs, out-of-range defaulting to the city pair. The
// arrests roundtrip rides the records store's own pack pair
// at the byte's edge values (the booking write's ceiling).
bool CustodyDropsSelfTest() {
    if (kCustodyDropCount != 5) return false;
    const CustodyDropDef& m = kCustodyDrops[kCustodyMrpdDrop];
    if (m.x != 479.84f || m.y != -1021.21f || m.z != 27.59f ||
        m.county)
        return false;
    if (kCustodyDrops[0].county || kCustodyDrops[4].county)
        return false;
    if (!kCustodyDrops[2].county || !kCustodyDrops[3].county)
        return false;
    if (CustodyNearestDrop(479.84f, -1021.21f) != kCustodyMrpdDrop)
        return false;
    if (CustodyNearestDrop(1851.0f, 3711.92f) != 2) return false;
    if (CustodyNearestDrop(-452.7f, 5998.0f) != 3) return false;
    if (CustodyNearestDrop(535.22f, -28.05f) != 0) return false;
    if (CustodyNearestDrop(-864.73f, -2363.62f) != 4) return false;
    return true;
}
bool CustodyModelSelfTest() {
    if (CustodyTransportVehModel(kCustodyMrpdDrop) != kCustodyVanCity)
        return false;
    if (CustodyTransportVehModel(2) != kCustodyVanCounty)
        return false;
    if (CustodyTransportVehModel(3) != kCustodyVanCounty)
        return false;
    if (CustodyTransportDriverModel(kCustodyMrpdDrop) !=
        kCustodyCopCity)
        return false;
    if (CustodyTransportDriverModel(2) != kCustodyCopCounty)
        return false;
    if (CustodyTransportVehModel(-1) != kCustodyVanCity) return false;
    if (CustodyTransportVehModel(99) != kCustodyVanCity) return false;
    return true;
}
// The transport reliability round (2026-10-20): the watchdog
// constants pinned exactly (window 18000 ms, 2 re-routes,
// fallback radius 25 m, beyond the arrival distance), a reset
// machine's blip/watchdog fields all at their zero shape, and
// the cancel gate's stage shape — enroute with a committed
// prisoner cancellable; a confirmed boarder, a warp in
// flight, and the loaded leg all locked. Native-free: the
// machine struct is poked and restored whole.
bool CustodyTransportSelfTest() {
    if (kPtxWdWindowMs != 18000) return false;
    if (kPtxWdProgressM <= 0.0f || kPtxMaxReroutes != 2)
        return false;
    if (kPtxRerouteFrac <= 0.0f || kPtxRerouteFrac >= 1.0f)
        return false;
    if (kPtxFallbackRadius != 25.0f ||
        kPtxFallbackRadius <= kPtxArriveDist)
        return false;
    if (kPtxEnrouteSpeed <= 0.0f) return false;
    const CustodyTransport saved = g_ptx;
    CustodyTransportReset();
    bool ok = g_ptx.stage == kPtxIdle && g_ptx.blip == 0 &&
              g_ptx.etaDone == 0 && g_ptx.wdBest == 0.0f &&
              g_ptx.wdAt == 0 && g_ptx.reroutes == 0 &&
              g_ptx.wdFallback == 0 && g_ptx.spawnSet == 0 &&
              !CustodyTransportCancellable();
    if (ok) {
        g_ptx.stage = kPtxEnroute;
        g_ptx.count = 1;
        ok = CustodyTransportCancellable();
    }
    if (ok) {
        g_ptx.stage = kPtxLoading;
        g_ptx.loading = 1; // a boarder is confirmed: locked
        ok = !CustodyTransportCancellable();
    }
    if (ok) {
        g_ptx.loading = 0;
        g_ptx.step = 1; // a warp is in flight: locked
        ok = !CustodyTransportCancellable();
    }
    if (ok) {
        g_ptx.step = 0;
        g_ptx.stage = kPtxToDrop; // the loaded leg: locked
        ok = !CustodyTransportCancellable();
    }
    g_ptx = saved;
    return ok;
}
bool CustodySelfTest() {
    if (kCustodyCap != 4) return false;
    RecPerson pin[2]{};
    pin[0].used = true;
    pin[0].seed = 424242u;
    pin[0].gender = 1;
    pin[0].arrests = 255;
    pin[0].timesStopped = 7;
    pin[0].touch = 9;
    pin[1].used = true;
    pin[1].seed = 13u;
    pin[1].arrests = 1;
    uint32_t w[256]{};
    RecPersonsPack(pin, 2, w);
    RecPerson out[kRecPersonCap];
    const int32_t n = RecPersonsUnpack(w, out, kRecPersonCap);
    return n == 2 && out[0].seed == 424242u &&
           out[0].arrests == 255 && out[0].timesStopped == 7 &&
           out[1].seed == 13u && out[1].arrests == 1;
}
// The presentation fix's static pins (custody page fix,
// 2026-10-19): the task enumerator resolved by name, the prop
// pair's hashes, a zeroed entry's un-presented shape, and the
// S2 branch shape of CustodyPedBusy — standing custody states
// busy, seated/free not. Native-free: CustodyPedBusy reads
// only the list, which the test pokes and restores whole.
bool CustodyPresentSelfTest() {
    if (kCodeTaskHandsUp != 0) return false;
    if (kCuffsPropMale != 0xB3A4937Du) return false;   // p_cs_cuffs_02_s
    if (kCuffsPropFemale != 0x3FCA4571u) return false; // prop_cs_cuffs_01
    if (kCuffsPropMale == kCuffsPropFemale) return false;
    CustodyEntry z{};
    if (z.state != kCustFree || z.presented != 0 ||
        z.cuffsProp != 0 || z.pflags != 0 || z.watch != 0 ||
        z.cuffed != 0)
        return false;
    CustodyEntry save[kCustodyCap];
    for (int32_t i = 0; i < kCustodyCap; ++i) save[i] = g_custody[i];
    for (int32_t i = 0; i < kCustodyCap; ++i) {
        g_custody[i].state = kCustFree;
        g_custody[i].ped = 0;
    }
    g_custody[0].ped = 4242;
    g_custody[0].state = kCustDetained;
    bool ok = CustodyPedBusy(4242);
    g_custody[0].state = kCustArrested;
    ok = ok && CustodyPedBusy(4242);
    g_custody[0].state = kCustSeated;
    ok = ok && !CustodyPedBusy(4242);
    ok = ok && !CustodyPedBusy(7777);
    // The cuff decision (cuff round): the package is wanted
    // exactly on the decision flag — an arrested base alone
    // (the officer uncuffed him) does not want it.
    g_custody[0].cuffed = 1;
    ok = ok && CustodyCuffWanted(g_custody[0]);
    g_custody[0].cuffed = 0;
    ok = ok && !CustodyCuffWanted(g_custody[0]);
    for (int32_t i = 0; i < kCustodyCap; ++i) g_custody[i] = save[i];
    return ok;
}

