// LSPDNX — Pullover (Phase 3 traffic stop) + the ped menus.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Phase 3 section; the ped-menu block
// splits into ped_menus.cpp at the next step).
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "custody.h"
#include "duty.h"
#include "doorlock.h"
#include "names.h"
#include "compulite_tables.h"

// ---------- Phase 3: traffic stop (pullover) ---------------------------------
// Slice 1: acquire -> initiate (on his own Code 3) -> pulled over ->
// marker -> let go. The core flow is LSPDFR 0.4.9's, as mined in
// PULLOVER-MINING.md: the stop does NOT compute a stop point — the
// driver is handed the game's own park task (TASK_VEHICLE_PARK, the
// native analog of LSPDFR's TaskParkVehicle) and finds his own spot;
// the stop SUPERVISES: progress checks, ONE re-task when the driver
// is not parking ("Driver was not parking, told to park"), then the
// hard-stop fallback ("Parking task ended, but not successfully.
// Forcing suspect to stop"). On top of that core sit StarkillerVv's
// specs: the target is the closest vehicle inside a +-45 deg cone
// ahead of the patrol car; initiation is the original LSPDNX's
// gesture set (horn tap / siren blip behind the target, from
// traffic.sc's LSPDNX_TRAFFIC_AUTO_PULLOVER and the foundation
// spec's Phase 3 gesture); the marker over the target is the
// original's, verbatim. THE OFFICER'S LIGHTING IS NEVER THE
// STOP'S (§14): nothing is snapshotted, engaged, held or
// restored — the DLS3 initiation gate means he is already on
// Code 3 when a stop can start, and his stage, siren and mute
// states are his for the stop's whole life.
// The original's own target dressing is kept too: mission entities,
// white blip at 0.45, hazards on, driver event-blocking + keep-task.
// Let-go is the original's menu release (the Pullover page's End
// Stop row — the original released from its Traffic menu), plus
// the original's siren-off cancel in its reconciled form: the
// cancel arms after a ~2 s post-latch delay (bookkeeping only —
// the plugin writes nothing and holds nothing, so the blip's
// own tail can never end the stop it started), then a debounced
// deliberate-off ends it (see PulloverTick and
// PHASE3-PULLOVER.md §§10/14).
// No custody in this slice; the addon plugins'
// mechanics are a deferred layer (PHASE3-PULLOVER.md) — the
// seams are the phase field, StopBegin/StopEnd, and the Pullover
// menu page's row table. Three later layers ride those seams: the
// scenario roll at the Stopped arrival (section 15), the
// persona hookup (section 16: the stop links its driver to a
// persona record, counts the stop on it, journals its lifecycle,
// and targeting honors the persona pullable opt-out), and the
// walk-up interaction at the driver's window (section 17: the
// help-text prompt, D-pad Right opens the stop menu, Request ID
// and Ticket work the persona this stop counted).
//
// Every native below is probed before first use (the Phase 2
// pattern): a missing park task fails initiation closed (nothing
// happens), the rest degrade individually.

constexpr int32_t kCtrlHorn = 86; // INPUT_VEH_HORN (dev_ng commands_pad.sch)

// The original's stop dressing as raw native values (dev_ng enums).
constexpr int32_t kStopMarkerType = 3;     // MARKER_ARROW_FLAT
constexpr int32_t kStopBlipColour = 4;     // BLIP_COLOUR_WHITE

// Acquisition: the original's FIND_TARGET range (traffic.sc: "closest
// vehicle within 15m ahead"); his cone is +-45 deg, so a candidate
// passes when its lateral offset is within its forward distance.
constexpr float kStopRange = 15.0f;
// Supervision timings: progress is sampled every 500 ms; a driver
// who is neither closing on the park point nor moving gets his one
// re-task after 6 s (LSPDFR's "told to park"); the absolute cap and
// the stopped-state abandonment distance are the original's numbers
// (25 s pull-over timeout, 45 m failsafe, traffic.sc stage 2/3).
// Siren-off cancel (§10's arming discipline on §14's doctrine):
// a deliberate lights/siren OFF ends the stop (his spec all
// along), but the initiation blip must never self-cancel it.
// The stop writes NOTHING to the officer's lighting — no engage,
// no hold, no restore — so the blip's second L3 press survives
// as his own off, and it stays off. The one residue is
// bookkeeping: for this long after StopBegin the cancel is
// simply not armed, and an off-sample inside the delay is the
// running baseline (it clears the observed-on latch), so the
// blip's tail can never read as a deliberate off. After the
// delay the cancel is the §10 form: observed-on latched from
// any on-sample under the stop (including a mid-stop turn-on)
// + this many consecutive off samples at the supervision
// cadence. The delay cannot be zero: a blip's off is
// indistinguishable from a deliberate off except by time.
// Initiation reliability (hardware, 2026-10-18): while a stop
// could start, acquisition re-runs on this cadence and the last
// valid target is held through probe gaps for the grace; a horn
// tap or siren blip opens an initiation window of this length,
// and the first valid in-cone target inside it starts the stop.
// Initiation lockout after a stop ends (hardware, 2026-10-18,
// §11): StopEnd re-primes the blip baseline to the state it left
// AND holds initiation off for this long; a deliberate blip
// after the lockout works normally. Under the §14 doctrine the
// plugin authors no siren edge at a stop's end at all (there is
// no restore left to leak one), so the pair is cheap insurance
// now — it also absorbs readback settling and the player's own
// siren changes across the end boundary.
constexpr int32_t kStopLockoutMs = 2500;

// Custom Pullover layer constants (section 12). The stop gains
// three mutually exclusive destination modes — follow, mimic,
// marker — beside the core's own delegation, and the parking
// delegation gains two extra hint kinds beside the core's.
// Hold-horn reposition threshold: the original's own value
// (traffic.sc's stage 3/4 horn hold fired at 800 ms).
constexpr int32_t kCpHornHoldMs = 800;
// Marker placement: the cursor is clamped to this radius around
// the suspect — he has to be able to drive there, and the stopped
// failsafe drops the stop at 45 m, so the cursor stays inside it.
constexpr float kPlaceRadius = 40.0f;
constexpr float kPlaceSeedAhead = 6.0f; // seed: in front of the suspect
constexpr float kPlaceSpeed = 14.0f;    // full-deflection slide, m/s
// Drive-to-coord flag words, from dev_ng's DRIVING_FLAGS enum:
// the original's mimic call (DF_SwerveAroundAllCars |
// DF_SteerAroundObjects) and its on-foot follow call
// (DF_StopForCars | DF_StopForPeds).
constexpr int32_t kFollowMimicFlags = 36; // 4 | 32
// Mimic feel (section 13, retuned 2026-10-19): the drive task
// is re-issued on the CP supervision cadence, not per tick, and
// it MIRRORS the officer's movement — the issued speed is the
// officer's own, capped at this creep, with no floor: a still
// officer issues nothing at all and the target stops with him,
// holding the formation offset captured when Mimic engaged.
// 2.5 m/s ≈ 9 km/h: a parking-lot creep — just above the DUI
// checkpoint's 2.0 m/s funnel speed, and far below Follow's
// road pace, which is what keeps the two modes distinct.
constexpr float kMimicCreepSpeed = 2.5f;
// The officer counts as moving at or above this speed — the
// section 13 block's own "nearly still" bound, kept; below it
// Mimic issues no drive task (his stillness is its stillness).
constexpr float kMimicMoveThreshold = 0.3f;
// Heading settle range: inside this distance of the formation
// point and nearly stopped, with the officer also still, one
// SET_ENTITY_HEADING aligns the car with the anchor and the
// drive task rests for that cycle (section 13) — the per-tick
// heading snap of the first build is gone. 2.0 m is also the
// drive task's own stop range, so "arrived" agrees with where
// the task itself brings the car to rest.
constexpr float kMimicArriveDist = 2.0f;
// Marker arrival (section 22): the marker kind is judged
// against the point itself — the car's centre within this
// distance of the marker — and its send is a drive to the
// point at the on-foot follow's point-to-point speed, with
// the mimic call's stop range, not the park delegation: a
// parking-spot seeker gives up early anywhere there is no
// spot to find (a ramp above all), and a placed marker is a
// point contract, not a hint.
constexpr float kMarkerDriveSpeed = 8.0f;
constexpr int32_t kMarkerBlipColour = 1;  // BLIP_COLOUR_RED

StopNatives g_sn;
void ProbeStopNatives() {
    if (g_sn.probed) return;
    g_sn.probed = true;
    g_sn.park = nativeIsAvailable(0x5b7af57d366861f2ULL);       // TASK_VEHICLE_PARK
    g_sn.tempAct = nativeIsAvailable(0xcd41d6f721cb9c3aULL);    // TASK_VEHICLE_TEMP_ACTION
    g_sn.clearTasks = nativeIsAvailable(0x03a927199a2dfe46ULL); // CLEAR_PED_TASKS
    g_sn.keepTask = nativeIsAvailable(0xabc2ca6f28903308ULL);   // SET_PED_KEEP_TASK
    g_sn.blockEvents = nativeIsAvailable(0x50274a7eaca3133aULL);// SET_BLOCKING_OF_NON_TEMPORARY_EVENTS
    g_sn.fwdSpeed = nativeIsAvailable(0xb2d5451cc5606248ULL);   // SET_VEHICLE_FORWARD_SPEED
    g_sn.sirenOn = nativeIsAvailable(0xe3f9ed416083bae0ULL);    // IS_VEHICLE_SIREN_ON
    g_sn.sirenAudioOn = nativeIsAvailable(0xfd37e16f7768e05aULL); // IS_VEHICLE_SIREN_AUDIO_ON
    g_sn.closestVeh = nativeIsAvailable(0xfe15feb341652241ULL); // GET_CLOSEST_VEHICLE
    g_sn.drawMarker = nativeIsAvailable(0x578727d52eacada6ULL); // DRAW_MARKER
    g_sn.offset = nativeIsAvailable(0xcacad935c0bee14fULL);     // GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS
    g_sn.blipAdd = nativeIsAvailable(0xefd6451bf0f3352fULL);    // ADD_BLIP_FOR_ENTITY
    g_sn.blipColour = nativeIsAvailable(0xa582ee8380437b1bULL); // SET_BLIP_COLOUR
    g_sn.blipScale = nativeIsAvailable(0x293a9399e902a33bULL);  // SET_BLIP_SCALE
    g_sn.blipRemove = nativeIsAvailable(0xffd8eb5462b07b59ULL); // REMOVE_BLIP
    g_sn.blipExists = nativeIsAvailable(0x12dd4a0b247d9b4dULL); // DOES_BLIP_EXIST
    g_sn.pedDone = nativeIsAvailable(0xb3822db3d538c8f3ULL);    // SET_PED_AS_NO_LONGER_NEEDED
    g_sn.vehDone = nativeIsAvailable(0x3d81769bec61bff8ULL);    // SET_VEHICLE_AS_NO_LONGER_NEEDED
    g_sn.followTask = nativeIsAvailable(0xbb97101b3b2dbef5ULL);   // TASK_VEHICLE_FOLLOW
    g_sn.driveToCoord = nativeIsAvailable(0x3b8f94419979a0b1ULL); // TASK_VEHICLE_DRIVE_TO_COORD
    g_sn.setHeading = nativeIsAvailable(0xbbf86885619695ceULL);   // SET_ENTITY_HEADING
    g_sn.groundZ = nativeIsAvailable(0x9cd4cbf2bbe10f00ULL);      // GET_GROUND_Z_FOR_3D_COORD
    g_sn.blipCoord = nativeIsAvailable(0xc5b823372b67998aULL);    // ADD_BLIP_FOR_COORD
    g_sn.driveWander = nativeIsAvailable(0xad6cdbcda713560aULL);  // TASK_VEHICLE_DRIVE_WANDER
    g_sn.smartFlee = nativeIsAvailable(0x7734082b0edb0be0ULL);    // TASK_SMART_FLEE_PED
    g_sn.leaveVeh = nativeIsAvailable(0x02f1caac7cb77e47ULL);     // TASK_LEAVE_VEHICLE
    g_sn.randomInt = nativeIsAvailable(0x5853b15f78e1a265ULL);   // GET_RANDOM_INT_IN_RANGE
    // Shoot outcome (section 15, the 2026-10-30 addition) —
    // every hash verified in dev_ng AND registered in the
    // host's native index before use:
    //   GIVE_WEAPON_TO_PED 0x9521fb98db6ddf50
    //     (commands_weapon.sch:191)
    //   TASK_SHOOT_AT_ENTITY 0x913e191f1f726271
    //     (commands_task.sch:2234; FIRING_TYPE_DEFAULT = 0)
    //   TASK_AIM_GUN_AT_ENTITY 0x636b3584208a6d73
    //     (commands_task.sch:2368; the felony stop's aim)
    //   TASK_COMBAT_PED 0xc1a74225341aa9fb
    //     (commands_task.sch:2463; callouts' combat call)
    //   IS_PED_SHOOTING 0xe323e6755636a70e
    //     (commands_ped.sch:3799; the pursuit's shots watch)
    //   HAS_PED_BEEN_DAMAGED_BY_WEAPON 0x6799f7dd0261990e
    //     (commands_weapon.sch; auto-panic's own fallback)
    g_sn.giveWeapon = nativeIsAvailable(0x9521fb98db6ddf50ULL);
    g_sn.shootAt = nativeIsAvailable(0x913e191f1f726271ULL);
    g_sn.aimGun = nativeIsAvailable(0x636b3584208a6d73ULL);
    g_sn.combatPed = nativeIsAvailable(0xc1a74225341aa9fbULL);
    g_sn.isShooting = nativeIsAvailable(0xe323e6755636a70eULL);
    g_sn.damagedByWeapon = nativeIsAvailable(0x6799f7dd0261990eULL);
    g_sn.dmgClear = nativeIsAvailable(0xe095496a833d555cULL);  // WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE
    g_sn.helpBegin = nativeIsAvailable(0xa83426f7ceded182ULL);   // BEGIN_TEXT_COMMAND_DISPLAY_HELP
    g_sn.helpEnd = nativeIsAvailable(0x89b545a74f93b1ddULL);     // END_TEXT_COMMAND_DISPLAY_HELP
    g_sn.standStill = nativeIsAvailable(0x83f5bcfffba26699ULL);  // TASK_STAND_STILL
    g_sn.createPedIn = nativeIsAvailable(0x487c17b41938052cULL); // CREATE_PED_INSIDE_VEHICLE
    g_sn.attachTow = nativeIsAvailable(0xad0c529621854370ULL);   // ATTACH_VEHICLE_TO_TOW_TRUCK
    g_sn.nodeHead = nativeIsAvailable(0x0fbea22dbe03ac23ULL);    // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
}

// The Pullover object (foundation spec Phase 3: a pullover object in
// core state, not feature globals). Plain members, no initializers:
// a global NSDMI aggregate makes GCC emit a DT_INIT_ARRAY dynamic
// initializer, which the loader forbids (the state rule) — .bss
// zero-init gives exactly the defaults named in the comments.
Pullover g_stop;

// Ask Questions feed queue (section 26 addendum, 2026-10-19):
// the Q&A pair is the tree's only back-to-back double ticker
// post — StopAskWindowQuestion posted the question line and
// the answer line through Notify() in the same call, and on
// this port a later ask's posts retire the standing pair
// instead of appending under it (StarkillerVv: "the last one
// is removed when asking a new one"). Every stacking-proven
// feed sequence in the tree posts its lines at DISTINCT
// times (the door toggles stacked one entry per toggle until
// the single-instance helpers were built to stop them —
// PHASE1-DOORFEED.md), and nothing in the tree removes a
// Q&A item (THEFEED_REMOVE_ITEM lives only in NotifyDoor /
// NotifyStage / NotifyMute / FleetNotify, none reachable
// from the ask path). So the pair no longer posts at press
// time: both lines are composed at the press (the derivation
// reads the stop's truths at the ask, unchanged) and queued
// here; StopAskFeedTick posts ONE line per frame from
// PulloverTick, so every conversation line is its own
// standing ticker entry, posted in its own frame like every
// ordinary notification — a later ask can only append.
// StopEnd clears the queue: a stopped conversation never
// leaks into the next stop.
constexpr int32_t kAskFeedCap = 8; // lines (4 pairs)
char g_askFeed[kAskFeedCap][640];
int32_t g_askFeedHead = 0;  // oldest queued line
int32_t g_askFeedCount = 0; // lines queued
void StopAskFeedClear() {
    g_askFeedHead = 0;
    g_askFeedCount = 0;
}
void StopAskFeedPush(const char* text) {
    if (g_askFeedCount == kAskFeedCap) {
        // Full (unreachable at human press rates — the queue
        // drains a line per frame): drop the oldest pending
        // line, never the one being asked now.
        g_askFeedHead = (g_askFeedHead + 1) % kAskFeedCap;
        g_askFeedCount = kAskFeedCap - 1;
    }
    const int32_t slot =
        (g_askFeedHead + g_askFeedCount) % kAskFeedCap;
    char* dst = g_askFeed[slot];
    int32_t i = 0;
    while (text && text[i] && i < 639) {
        dst[i] = text[i];
        ++i;
    }
    dst[i] = 0;
    ++g_askFeedCount;
}
void StopAskFeedTick() {
    if (g_askFeedCount == 0) return;
    Notify(g_askFeed[g_askFeedHead]);
    g_askFeedHead = (g_askFeedHead + 1) % kAskFeedCap;
    --g_askFeedCount;
}

// Marker placement mode (officer-side UI, section 12): while
// active the menu is closed and a red ground cursor is being
// placed with the left stick. It is NOT stop state — the stop
// does not change until confirm — and it aborts home the moment
// the stop ends, the menu reopens, or the player goes away. The
// arm flags keep the menu's own A/B press (the one that opened
// placement) from confirming or cancelling on its first frame:
// each button arms only after it has been seen released.
MarkerPlace g_place;

// The D-pad Right combo arm (section 20): while the officer
// stands in the vehicle-menu zone (by the stop car), a Right
// press does not open the plain window/ped menu on its edge —
// it arms this window instead, and only its lapse (or an A
// press inside it, which opens the Vehicle page) resolves the
// press. Officer-side input state like MarkerPlace, NOT stop
// state — but StopBegin/StopEnd clear it like the rest, so a
// press can never outlive the stop it was pressed in.
int32_t g_stopRightArmAt = 0;   // arm time, 0 = not armed
bool g_stopRightArmPed = false; // the deferred opener: ped page
                                // (true) or Traffic Stop menu
                                // (false, section 25)
Vehicle g_stopRightArmVeh = 0;  // the vehicle the pending arm is
                                // about: the stop car for a coupled
                                // arm, the approached car for a
                                // standalone one (section 20
                                // addendum) — a pending arm always
                                // names its vehicle
bool g_stopRightArmSolo = false; // the arm was raised with NO stop
                                // context (the decoupled arm): no
                                // plain opener was deferred, so its
                                // lapse retires silently and its
                                // resolution binds standalone
bool g_stopOutMenuPrev = false; // section 27: StopDriverOut's
                                // value on the last PulloverTick —
                                // the order-out menu switch fires
                                // on its rising edge only

bool StopActive() { return g_stop.phase != 0; }

float StopDist2D(Vector3 a, Vector3 b) {
    const float dx = a.x - b.x, dy = a.y - b.y;
    // DoorSqrt: this freestanding link has no libm sqrtf (the
    // DoorLock section's Newton helper serves the whole file).
    return DoorSqrt(dx * dx + dy * dy);
}
bool StopHornJust() {
    if (g_welcomeGate) return false; // welcome screen consumption
    return PAD::IS_CONTROL_JUST_PRESSED(0, kCtrlHorn) ||
           PAD::IS_CONTROL_JUST_PRESSED(2, kCtrlHorn) ||
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCtrlHorn) ||
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(2, kCtrlHorn);
}

// A gameplay press for the stop's on-foot interactions, read
// the way the ORIGINAL reads its walk-up press — traffic.sc:
// IS_CONTROL_JUST_PRESSED(PLAYER_CONTROL, INPUT_FRONTEND_
// RIGHT), group 0 carrying the frontend id (its menu reads
// are PLAYER_CONTROL throughout). CtrlJust reads group 2
// only: that serves the menu (whose presses land on
// capture-disabled controls, read through the disabled
// variant) and the in-vehicle frontends, but on this port
// the on-foot gameplay edge does not report there — at the
// window the press armed nothing and the traffic stop menu
// never opened (hardware 2026-10-18; the same group-2-only
// read is DoorLock's, whose toggles have likewise never
// logged on hardware). Same four-variant shape as
// StopHornJust: both groups, normal and disabled — the
// group-2 edge still counts wherever it does report.
bool StopPadJust(int32_t action) {
    if (g_welcomeGate) return false; // welcome screen consumption
    // LB held turns D-pad Right into the Backup menu's opener
    // (BACKUP.md) and D-pad Left into the Pullover menu's
    // opener (section 28): while LB is down, every plain-Right
    // and plain-Left context reading through this helper stands
    // down, so one press can never both open a menu and fire a
    // stop / duty / garage / custody / checkpoint action
    // underneath it. (The Left term arrived with the checkpoint
    // prompts' move to D-pad Left, 2026-10-19; no other caller
    // passes kCtrlLeft to this helper.)
    if ((action == kCtrlRight || action == kCtrlLeft) &&
        CtrlDown(kCtrlLb))
        return false;
    return PAD::IS_CONTROL_JUST_PRESSED(0, action) ||
           PAD::IS_CONTROL_JUST_PRESSED(2, action) ||
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, action) ||
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(2, action);
}

// One candidate against the original's filters and his cone: not
// the player's car, a live driver in the seat, no emergency
// vehicles (traffic.sc DPAD_INITIATE's IS_VEHICLE_SIREN_AUDIO_ON
// rejection), inside +-45 deg and the 15 m range. Shared by the
// acquisition fan and the initiation latch, so a target is judged
// by exactly one rule wherever it is picked up.
bool StopCandidate(Vehicle officerVeh, Ped playerPed, Vehicle v,
                   Ped& outDriver, float& outDist) {
    if (!v || v == officerVeh) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(v)) return false;
    if (!g_p2n.seatPed) return false;
    const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1, false);
    if (!drv || drv == playerPed) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(drv) ||
        ENTITY::IS_ENTITY_DEAD(drv, true))
        return false;
    // Persona opt-out (section 16): a driver whose EXISTING
    // persona record is flagged unpullable is never a candidate.
    // Lookup ONLY — targeting must never create a record: the
    // acquisition fan probes many peds and the pool holds 16. A
    // driver with no record is pullable by default.
    const PersonaRec* pr = FindPersona(int32_t(drv));
    if (pr && !pr->pullable) return false;
    if (g_sn.sirenAudioOn && VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(v))
        return false; // emergency vehicle (the original's rule)
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officerVeh, false);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(officerVeh);
    const float rx = fw.y, ry = -fw.x; // right vector, 2D
    const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
    const float dx = vp.x - pp.x, dy = vp.y - pp.y;
    const float fwdC = dx * fw.x + dy * fw.y;
    if (fwdC <= 0.5f) return false;
    const float latC = dx * rx + dy * ry;
    if (latC > fwdC || latC < -fwdC) return false; // outside +-45 deg
    const float d = DoorSqrt(dx * dx + dy * dy);
    if (d > kStopRange) return false;
    outDriver = drv;
    outDist = d;
    return true;
}

// Acquisition (his spec): the closest vehicle inside the +-45 deg
// cone ahead of the patrol car, within the original's 15 m. There
// is no pool walk in the plugin, so the cone is probed with the
// original's own call (GET_CLOSEST_VEHICLE, flags 71) on a fan of
// points in the car's frame; every returned candidate then faces
// the exact cone test via StopCandidate, and the closest valid one
// wins. The fan (reliability fix, 2026-10-18) runs down the
// centerline and both diagonals at 5/10/15 m with +-6 m laterals
// and a 6 m probe radius: the discs overlap, so every spot inside
// the cone and the range sits inside at least one probe's radius
// and a dead-ahead car cannot fall between probes.
Vehicle StopAcquire(Vehicle officerVeh, Ped playerPed, Ped& outDriver) {
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officerVeh, false);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(officerVeh);
    const float rx = fw.y, ry = -fw.x; // right vector, 2D
    Vehicle best = 0;
    Ped bestDriver = 0;
    float bestD = kStopRange + 1.0f;
    static constexpr float kProbeFwd[3] = {5.0f, 10.0f, 15.0f};
    static constexpr float kProbeLat[3] = {-6.0f, 0.0f, 6.0f};
    for (float f : kProbeFwd) {
        for (float l : kProbeLat) {
            const Vector3 pt =
                g_sn.offset
                    ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                          officerVeh, MakeVec(l, f, 0.0f))
                    : MakeVec(pp.x + fw.x * f + rx * l,
                              pp.y + fw.y * f + ry * l, pp.z);
            const Vehicle v =
                VEHICLE::GET_CLOSEST_VEHICLE(pt, 6.0f, 0, 71);
            Ped drv = 0;
            float d = 0.0f;
            if (!StopCandidate(officerVeh, playerPed, v, drv, d))
                continue;
            if (d >= bestD) continue;
            best = v;
            bestDriver = drv;
            bestD = d;
        }
    }
    outDriver = bestDriver;
    return best;
}

// Hand the driver the park task. The position is a HINT, not a
// computed stop point: a spot ahead of the target's own position,
// biased to its right — CTaskVehiclePark chooses the actual parking
// placement and maneuver (that choice is the delegation LSPDFR
// makes). Park type 1 = park forward, tolerance 20.0 (the values
// the native's documentation blesses), lights kept on so the stopped
// car sits naturally lit.
void StopTaskParkAt(Vector3 hint, float heading) {
    Pullover& s = g_stop;
    s.parkX = hint.x;
    s.parkY = hint.y;
    s.parkZ = hint.z;
    TASK::TASK_VEHICLE_PARK(s.driver, s.veh, hint, heading, 1, 20.0f,
                            true);
    const Vector3 tp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
    s.lastDistToPark = StopDist2D(tp, hint);
    s.taskedAt = MISC::GET_GAME_TIMER();
    s.stillChecks = 0;
}
// The marker send (section 22): drive TO the point, not the
// park delegation. TASK_VEHICLE_PARK is a parking-spot seeker
// — it picks its own placement near the coords and gives up
// early anywhere no spot exists (a ramp: hardware 2026-10-18,
// the car came to rest well short of the marker and the
// distance-blind stillness arrival sealed it as "arrived").
// A placed marker is a point contract, so the send is the CP
// layer's proven point drive — TASK_VEHICLE_DRIVE_TO_COORD
// with the mimic call's flags and stop range, at the on-foot
// follow's point-to-point speed — carrying StopTaskParkAt's
// bookkeeping, so phase-1 supervision measures, gates and
// re-tasks it like any other tasking. Should the drive
// native's probe ever be missing, fall back to the
// delegation: worse, but the marker send is never lost
// outright.
void StopDriveToMarker() {
    Pullover& s = g_stop;
    const Vector3 pt = MakeVec(s.markX, s.markY, s.markZ);
    if (!g_sn.driveToCoord) {
        StopTaskParkAt(pt, s.markHeading);
        return;
    }
    TASK::TASK_VEHICLE_DRIVE_TO_COORD(
        s.driver, s.veh, pt, kMarkerDriveSpeed, 0,
        uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh)), kFollowMimicFlags,
        2.0f, 4.0f);
    s.parkX = pt.x;
    s.parkY = pt.y;
    s.parkZ = pt.z;
    const Vector3 tp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
    s.lastDistToPark = StopDist2D(tp, pt);
    s.taskedAt = MISC::GET_GAME_TIMER();
    s.stillChecks = 0;
}
void StopTaskPark() {
    Pullover& s = g_stop;
    const Vector3 tp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
    const Vector3 hint =
        g_sn.offset
            ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                  s.veh, MakeVec(3.0f, 18.0f, 0.0f))
            : tp;
    StopTaskParkAt(hint, ENTITY::GET_ENTITY_HEADING(s.veh));
}

// The follow-me endpoint / Behind Me point (section 12): behind
// the officer's current vehicle by a gap that fits both cars —
// half the officer's length + half the target's length + 2 m,
// lengths from GET_MODEL_DIMENSIONS (the fleet test's native;
// 4.6 m fallbacks when its probe is missing) — heading = the
// officer's heading, so the target parks behind him facing his
// way.
bool StopBehindPoint(Vector3& outPt, float& outHeading) {
    Pullover& s = g_stop;
    Ped ped = 0;
    if (!PlayerReady(ped) || !g_p2n.vehIn) return false;
    const Vehicle ov = OfficerVehicle(ped);
    if (!ov) return false;
    float lenO = 4.6f, lenT = 4.6f;
    if (g_p2n.modelDims) {
        Vector3 mn{}, mx{};
        MISC::GET_MODEL_DIMENSIONS(
            uint32_t(ENTITY::GET_ENTITY_MODEL(ov)), &mn, &mx);
        if (mx.y - mn.y > 1.0f) lenO = mx.y - mn.y;
        MISC::GET_MODEL_DIMENSIONS(
            uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh)), &mn, &mx);
        if (mx.y - mn.y > 1.0f) lenT = mx.y - mn.y;
    }
    const Vector3 op = ENTITY::GET_ENTITY_COORDS(ov, false);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(ov);
    const float gap = lenO * 0.5f + lenT * 0.5f + 2.0f;
    outPt = MakeVec(op.x - fw.x * gap, op.y - fw.y * gap, op.z);
    outHeading = ENTITY::GET_ENTITY_HEADING(ov);
    return true;
}
bool StopComputeParkPoint(int32_t kind, Vector3& pt, float& heading) {
    Pullover& s = g_stop;
    if (kind == kParkMarker) {
        pt = MakeVec(s.markX, s.markY, s.markZ);
        heading = s.markHeading;
        return true;
    }
    if (kind == kParkBehind) return StopBehindPoint(pt, heading);
    return false;
}
// Re-issue the parking delegation for the stop's current hint
// kind, at a fresh point — the supervision re-task path, so a
// re-task goes to the same destination family as the first task.
void StopReissuePark() {
    Pullover& s = g_stop;
    // The marker kind drives to its point (section 22); the
    // park delegation serves the core and behind-me hints.
    if (s.parkKind == kParkMarker) {
        StopDriveToMarker();
        return;
    }
    Vector3 pt{};
    float heading = 0.0f;
    if (s.parkKind != kParkCore &&
        StopComputeParkPoint(s.parkKind, pt, heading)) {
        StopTaskParkAt(pt, heading);
        return;
    }
    StopTaskPark();
}
// Enter (or re-enter) the parking phase with a hint kind — the
// shared release-and-repark machinery behind the follow endpoint,
// the hold-horn reposition and the marker send (section 12). A
// phase transition inside the same stop: startedAt, the
// cancel-arm clock and the persona are NOT
// touched; the arrival guard and the timeout restart from
// parkAt, and the driver's current task is cleared before the
// fresh delegation, as at StopBegin.
void StopEnterParking(int32_t kind) {
    Pullover& s = g_stop;
    const int32_t now = MISC::GET_GAME_TIMER();
    s.phase = 1;
    s.parkKind = kind;
    s.parkAt = now;
    s.retasked = false;
    s.hardStop = false;
    s.superviseAt = now;
    s.stillChecks = 0;
    // A re-task into the parking phase supersedes an Order Out
    // (section 18): the driver is being directed to move the car
    // again, so he gets back in and drives — the order-out state
    // belongs to the stopped hold this transition leaves. A
    // standoff (section 15) is a stopped-hold state too: the
    // reposition supersedes it the same way, and the task clear
    // below retires its aim with the rest of his tasking.
    s.orderedOut = false;
    s.standoff = 0;
    s.standoffAt = 0;
    s.standoffSince = 0;
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(s.driver);
    StopReissuePark();
}

void StopBegin(Vehicle veh, Ped driver, Vehicle officerVeh,
               const char* via) {
    Pullover& s = g_stop;
    const int32_t now = MISC::GET_GAME_TIMER();
    // The doctrine's precedence in one line: a formal stop
    // owns the interaction space outright — any contact
    // binding lapses as the stop begins (belt and braces: a
    // stop can start while a contact subject stands nearby,
    // even though contacts only ever bind at phase 0).
    ContactClear();
    s.phase = 1;
    s.veh = veh;
    s.driver = driver;
    s.officerVeh = officerVeh;
    s.startedAt = now;
    s.superviseAt = now;
    s.retasked = false;
    s.hardStop = false;
    s.holdAt = 0;
    s.sirenSeenOn = false;
    s.sirenOffChecks = 0;
    s.sirenCheckAt = now;
    // A fresh stop always starts in pure core behavior (the
    // sequencing rule): every Custom Pullover field starts at its
    // zero value.
    s.cpMode = kCpModeNone;
    s.followState = 0;
    s.parkKind = kParkCore;
    s.parkAt = now;
    s.markBlip = 0;
    s.cpAt = now;
    s.offStillChecks = 0;
    s.mimicForm = false;
    s.mimicSideLeft = false;
    s.hornHoldAt = 0;
    s.hornFired = false;
    // Persona hookup (section 16): link the driver to his
    // persona record through the store's one create path (the
    // record is reserved now; the core tick generates it and
    // fires EV_PERSONA_CREATED). A full pool leaves the stop
    // unlinked (slot -1) and it simply runs uncounted — nothing
    // else about the stop changes.
    s.personaSlot = PersonaEnsureSlot(int32_t(driver));
    s.countedStopped = false;
    s.idRequested = false;
    s.ticketIssued = false;
    // Stop The Ped state (section 18) starts clean like the rest.
    s.orderedOut = false;
    s.standoff = 0;
    s.standoffAt = 0;
    s.standoffSince = 0;
    s.impairRolled = false;
    s.impairBac = 0;
    s.impairDrugs = false;
    s.questionIdx = 0;
    s.askMask = 0;
    s.breathDone = false;
    s.swabDone = false;
    s.friskFound = false;
    s.friskItem = 0;
    // Traffic Policer (section 19) + vehicle search (section 20)
    // state starts clean like the rest.
    s.vehRecRolled = false;
    s.vehInsValid = false;
    s.vehRegValid = false;
    s.offenceIdx = 0;
    s.offenceMask = 0;
    s.vehSearchedMask = 0;
    s.vehFoundMask = 0;
    for (int32_t i = 0; i < 5; ++i) s.vehAreaItem[i] = 0;
    g_place.active = false;
    // The stop owns the machine now: the idle targeting and the
    // initiation window reset (they rebuild after the stop ends).
    s.targetVeh = 0;
    s.targetName = nullptr;
    s.targetModel = 0;
    s.windowUntil = 0;
    s.windowVia = 0;
    // The officer's lighting is NOT touched (§14 doctrine): no
    // stage set, no siren engage, no mute write, and no snapshot
    // to restore later — the DLS3 initiation gate means he is
    // already on Code 3 when a stop can start, and his stage,
    // siren and mute states stay entirely his for the stop's
    // whole life.
    // Target dressing, the original's START_PULLOVER_DIRECT set.
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(veh, true, true);
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(driver, true, true);
    // Sweep before overwrite (section 23): a stored handle is
    // removed through the verified remover, never just
    // dropped — after a proper StopEnd the field is already
    // 0 and this is a no-op, but the blip invariant holds by
    // construction here, not by assumption.
    StopRemoveBlip(s.blip);
    if (g_sn.blipAdd) {
        s.blip = HUD::ADD_BLIP_FOR_ENTITY(veh);
        if (s.blip) {
            if (g_sn.blipColour)
                HUD::SET_BLIP_COLOUR(s.blip, kStopBlipColour);
            if (g_sn.blipScale) HUD::SET_BLIP_SCALE(s.blip, 0.45f);
            // A recycled handle (the same car re-stopped is
            // the prime case) must not arrive pre-condemned
            // by the graveyard (section 23 addendum).
            BlipGraveyardForget(s.blip);
        }
    }
    if (g_p2n.setInd) { // hazards: both sides (MG's two-call pattern)
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(veh, true, true);
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(veh, false, true);
    }
    if (g_sn.blockEvents)
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(driver, true);
    if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(driver, true);
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(driver);
    StopTaskPark();
    Notify("Traffic stop - vehicle pulling over");
    const uint32_t startModel = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    StopLogStart(VehicleModelKey(startModel), startModel, via);
    // The stop has latched: journal it (section 16). a = the
    // driver ped, b = his persona slot (-1 when unlinked).
    PushEvent(LxApi::EV_STOP_STARTED, int32_t(driver), s.personaSlot);
    // Prime the idle blip baseline to the siren state as it
    // stands (§11 insurance, kept under §14): the plugin authored
    // no change here — the state is the player's own — but the
    // baseline is maintained only while idle, and priming it at
    // both ends of the stop keeps the whole stop from leaving it
    // stale. The read is the gate's own (DlsSirenGateState):
    // the sounding state the idle tick compares against, in
    // both DLS modes (universal since 2026-11-13) — the
    // baseline and the sample must speak the same state or
    // the edge lies.
    s.prevSiren = g_sn.sirenOn
                      ? DlsSirenGateState(
                            officerVeh,
                            VEHICLE::IS_VEHICLE_SIREN_ON(officerVeh),
                            g_sn.sirenAudioOn &&
                                VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(
                                    officerVeh))
                      : true;
}

// Stop end reasons. No end touches the officer's lighting (§14):
// the stop never engaged any, so there is nothing to restore —
// the player's stage, siren and mute states are exactly as he
// left them on every path.
// Value 1 is the siren-off cancel again, in its reconciled form
// (§10's discipline on §14's doctrine): the first build's raw
// per-tick cancel fired the moment a stop started (the blip's
// own falling edge); the second build deleted it outright and
// overshot — a deliberate L3-off is his spec for ending a stop.
// Now it is armed (post-latch arm delay passed + siren observed
// on under the stop) and debounced (two consecutive off
// samples), so only a deliberate off ends it.
// The stations.txt spelling of an end reason (StopLogEnd): the
// next hardware run reads which path ended each stop.
const char* StopEndReasonName(int32_t why) {
    switch (why) {
        case kStopLetGo: return "letgo";
        case kStopSirenOff: return "sirenoff";
        case kStopAbandoned: return "droveoff";
        case kStopDuty: return "duty";
        case kStopLost: return "targetlost";
        case kStopFled: return "fled";
        case kStopTowed: return "towed";
        case kStopInsured: return "insurance";
        default: return "other";
    }
}
// Blip graveyard (section 23 addendum): handles whose same-
// tick verified removal the game still refused. REMOVE_BLIP
// is the only teardown path dev_ng documents, so a refused
// removal cannot be escalated to a stronger call — it can be
// RETRIED, across ticks instead of three times inside one.
// The janitor walks the slots on the stop's supervision
// cadence: a slot whose blip no longer exists is freed; a
// slot whose blip still exists is removed again.
constexpr int32_t kBlipGraveyard = 8;
Blip g_blipGraveyard[kBlipGraveyard];
int32_t g_blipGraveAt = 0; // next janitor pass (game timer)
void BlipGraveyardPark(Blip h) {
    if (!h) return;
    for (int32_t i = 0; i < kBlipGraveyard; ++i) {
        if (g_blipGraveyard[i] == h) return; // already condemned
        if (!g_blipGraveyard[i]) {
            g_blipGraveyard[i] = h;
            return;
        }
    }
}
void BlipGraveyardForget(Blip h) {
    if (!h) return;
    for (int32_t i = 0; i < kBlipGraveyard; ++i)
        if (g_blipGraveyard[i] == h) g_blipGraveyard[i] = 0;
}
// A parked handle names a LIVE blip when the game has
// recycled the value into one of the tracked live blips the
// stop system can see: the running stop's two blips and the
// custody route blip (both re-created through ADD_BLIP_*
// after their predecessors were removed — a removal that
// stuck is exactly the case where the value comes back).
// A recycled handle's condemnation is stale: the janitor
// and the orphan sweep free the slot instead of removing
// the live blip under it. The remaining blip families
// (stations, checkpoint, custody entries + transport,
// tools, callout, backup, pursuit) are declared below this
// section, so their half of the guard is defined with the
// pursuit block and forward-declared here (audit J-01).
bool BlipHandleIsLiveOther(Blip h);
bool BlipHandleIsLive(Blip h) {
    if (!h) return false;
    if (g_stop.phase != 0 &&
        (h == g_stop.blip || h == g_stop.markBlip))
        return true;
    if (g_custodyRouteBlip != 0 && h == g_custodyRouteBlip)
        return true;
    return BlipHandleIsLiveOther(h);
}
void BlipGraveyardTick() {
    bool any = false;
    for (int32_t i = 0; i < kBlipGraveyard; ++i)
        if (g_blipGraveyard[i]) any = true;
    if (!any) return;
    if (!g_sn.blipExists || !g_sn.blipRemove) return;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (now - g_blipGraveAt < kStopSuperviseMs) return;
    g_blipGraveAt = now;
    for (int32_t i = 0; i < kBlipGraveyard; ++i) {
        Blip h = g_blipGraveyard[i];
        if (!h) continue;
        if (BlipHandleIsLive(h)) {
            g_blipGraveyard[i] = 0; // recycled into a live blip
            continue;
        }
        if (!HUD::DOES_BLIP_EXIST(h)) {
            g_blipGraveyard[i] = 0; // gone: the retry landed
            continue;
        }
        Blip again = h;
        HUD::REMOVE_BLIP(&again);
    }
}

// Remove one stop-owned blip and PROVE it is gone (section 13).
// Everywhere else in this plugin a remove is taken on faith (the
// station keeper re-checks its blips on a cadence instead), but
// the stop is the one place a leftover is user-visible forever:
// an ENTITY blip is silently cleaned up by the game when its
// entity despawns, while a COORD blip has no such cleanup — a
// single no-op remove of the standing marker's blip would
// outlive the stop indefinitely (hardware, 2026-10-18: "Blip
// has to be erased with the stop"). So: remove, zero the field,
// then verify with DOES_BLIP_EXIST and re-issue the remove
// (bounded) while the blip still exists. Without the verify
// probe the remove stands exactly as before — the probe is
// registered on the target, so the verified path is the one
// that runs.
void StopRemoveBlip(Blip& h) {
    if (!h) return;
    const Blip saved = h;
    if (g_sn.blipRemove) HUD::REMOVE_BLIP(&h);
    h = 0;
    if (g_sn.blipExists && g_sn.blipRemove) {
        for (int32_t i = 0; i < 3 && HUD::DOES_BLIP_EXIST(saved); ++i) {
            Blip again = saved;
            HUD::REMOVE_BLIP(&again);
        }
    }
    // The verification's tail (section 23): a blip the game
    // still reports after the retries is a fact the session
    // log must carry — silently giving up here is what let a
    // surviving blip stay invisible in every stations.txt.
    // It is also not the last word anymore (section 23
    // addendum): the handle is parked in the blip graveyard,
    // and the janitor keeps removing it on a cadence until
    // the game agrees it is gone — a removal the game refuses
    // inside one tick gets the whole session to land.
    if (g_sn.blipExists && HUD::DOES_BLIP_EXIST(saved)) {
        StopLogCp("blip stuck after remove");
        BlipGraveyardPark(saved);
    }
}
// One verified removal against a raw handle, for the orphan
// sweep: REMOVE_BLIP, then re-check DOES_BLIP_EXIST and
// re-issue (bounded) while the game still reports the blip.
// True when the blip is provably gone; a survivor is
// (re)parked for the janitor, a fallen handle is un-parked —
// its condemnation is spent either way.
bool StopBlipSweepRemove(Blip h) {
    if (!h) return true;
    if (!g_sn.blipRemove) return true; // no remover to prove with
    if (g_sn.blipExists && !HUD::DOES_BLIP_EXIST(h)) {
        BlipGraveyardForget(h);
        return true;
    }
    Blip x = h;
    HUD::REMOVE_BLIP(&x);
    if (!g_sn.blipExists) return true; // faith-based, as above
    for (int32_t i = 0; i < 3 && HUD::DOES_BLIP_EXIST(h); ++i) {
        Blip again = h;
        HUD::REMOVE_BLIP(&again);
    }
    if (!HUD::DOES_BLIP_EXIST(h)) {
        BlipGraveyardForget(h);
        return true;
    }
    BlipGraveyardPark(h);
    return false;
}
void StopLogOrphanSwept(uint32_t model, Blip h, bool ownStop) {
    char line[kStopLogLineCap];
    const int cap = kStopLogLineCap;
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, cap, "blip orphan swept ");
    if (ownStop) {
        LogCat(line, len, cap, "stop=");
        LogHex32(line, len, cap, model);
        LogCat(line, len, cap, " ");
    }
    LogCat(line, len, cap, "h=");
    LogHex32(line, len, cap, uint32_t(h));
    StopLogCp(line);
}
// Orphan sweep — StopEnd's tail guarantee (convicted firing,
// hardware 2026-10-19, stations.txt lspdnx-stations_35: two
// checkpoint stops on the SAME car back to back; the second
// stop's own end removal was refused inside its tick — the
// "blip stuck after remove" line sits directly before that
// stop's "end why=letgo" line, StopRemoveBlip's burst being
// emitted before StopLogEnd inside the same StopEnd — and
// the orphan then stood next to the NEXT stop's live blip:
// two stop blips at once). The burst's weakness is its
// shape: four removes inside ONE tick are all subject to
// the same refusal, and after the end the only retry was
// the janitor's unverified once-per-cadence remove, with
// no escalation and no bound — a stop blip could outlive
// its stop indefinitely. The sweep gives the end path a
// second, separate verified attempt on the finished stop's
// own handles, then walks the whole parked set: an orphan
// from any earlier stop gets a fresh verified attempt at
// EVERY later StopEnd, each in a new tick, outside the
// refusal window that defeated the burst. A handle the
// sweep actually rescues is logged; a clean end (nothing
// existing to rescue) stays quiet.
void StopBlipOrphanSweep(Blip endedBlip, Blip endedMark,
                         uint32_t endModel) {
    if (!g_sn.blipRemove || !g_sn.blipExists) return;
    const Blip own[2] = {endedBlip, endedMark};
    for (int32_t i = 0; i < 2; ++i) {
        const Blip h = own[i];
        if (!h) continue;
        if (!HUD::DOES_BLIP_EXIST(h)) {
            BlipGraveyardForget(h);
            continue;
        }
        if (StopBlipSweepRemove(h))
            StopLogOrphanSwept(endModel, h, true);
    }
    for (int32_t i = 0; i < kBlipGraveyard; ++i) {
        const Blip h = g_blipGraveyard[i];
        if (!h) continue;
        if (h == own[0] || h == own[1]) continue; // tried above
        if (BlipHandleIsLive(h)) {
            g_blipGraveyard[i] = 0; // stale condemnation
            continue;
        }
        if (!HUD::DOES_BLIP_EXIST(h)) {
            g_blipGraveyard[i] = 0; // gone on its own
            continue;
        }
        if (StopBlipSweepRemove(h)) StopLogOrphanSwept(0, h, false);
    }
}
void StopEnd(int32_t why) {
    Pullover& s = g_stop;
    if (s.phase == 0) return;
    // Captured for the orphan sweep at the tail: the verified
    // removers below zero both fields in place, so the ended
    // stop's handles must be read before any teardown runs.
    const Blip endedBlip = s.blip;
    const Blip endedMark = s.markBlip;
    // Vehicle services (section 20): an in-flight call is torn
    // down with the stop (the responder is released, nothing
    // keeps ticking); a responder already departing with the
    // handed-over car survives — its tick finishes the despawn.
    // The combo arm dies with the stop too.
    StopServiceTeardown();
    // Backup's stop-context units end with the stop (they are
    // dismissed here, or adopted by a stop-born pursuit through
    // the fled deferral — BackupOnStopEnd holds the rule).
    BackupOnStopEnd(why);
    g_stopRightArmAt = 0;
    g_stopRightArmVeh = 0;
    g_stopRightArmSolo = false;
    // An unposted Q&A tail dies with its stop (section 26
    // addendum): the conversation belongs to this driver.
    StopAskFeedClear();
    // Journal the end (section 16): every end path funnels
    // through here exactly once, so this is the one ended event
    // per stop. a = the reason (StopEndWhy), b = the driver ped
    // (captured now — teardown releases him below).
    PushEvent(LxApi::EV_STOP_ENDED, why, int32_t(s.driver));
    const int32_t now = MISC::GET_GAME_TIMER();
    const bool vehOk = s.veh && ENTITY::DOES_ENTITY_EXIST(s.veh);
    const bool drvOk = s.driver && ENTITY::DOES_ENTITY_EXIST(s.driver);
    // Custody handoff (cuff round, 2026-10-19): a driver owned
    // by a custody entry is NOT the stop's to release, in ANY
    // state — standing at the window, grabbed, or SEATED IN
    // THE OFFICER'S CAR on the way to the cells. The release
    // block below (tasks cleared, keep-task off, entity handed
    // back) ran unconditionally on every end, siren-off
    // included: his hardware run — arrest the driver, place
    // him in the cruiser, drive, turn the sirens off, stop
    // ends, and the released suspect climbed OUT of the car.
    // Custody's Place state is the sole authority over him
    // from the claim on; the stop's remaining teardown
    // (blips, the stop vehicle, services, backup) proceeds.
    const bool drvCustody = drvOk && CustodyHasEntry(s.driver);
    if (drvCustody) StopLogCp("stop end: driver in custody - no release");
    // Captured for the stations.txt event line before anything is
    // released (the entity may already be gone on the lost path).
    const uint32_t endModel =
        vehOk ? uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh)) : 0;
    const char* endName = endModel ? VehicleModelKey(endModel) : nullptr;
    // Custom Pullover teardown (sections 12/13): BOTH stop-owned
    // blips — the core target blip and the standing marker's
    // coord blip — go with the stop, through the verified
    // remover, and placement aborts home; the mode fields join
    // the zeroed block below. Every end path funnels through
    // here, so this is the whole of the blip invariant: when
    // StopEnd returns, no stop-owned blip exists.
    StopRemoveBlip(s.markBlip);
    g_place.active = false;
    StopRemoveBlip(s.blip);
    if (vehOk && g_p2n.setInd) {
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(s.veh, true, false);
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(s.veh, false, false);
    }
    if (drvOk && !drvCustody) {
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(s.driver);
        if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(s.driver, false);
        if (g_sn.blockEvents)
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(s.driver, false);
        if (g_sn.pedDone) {
            Ped d = s.driver;
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&d);
        }
    }
    if (vehOk && g_sn.vehDone) {
        Vehicle v = s.veh;
        ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
    }
    // Seated-driver release (section 24): on the ends where
    // the driver is left seated in his car — letgo, the
    // siren-off cancel, drove-off, duty — the released driver
    // takes the car back into traffic himself. The release
    // above restores his state (tasks cleared, keep-task off,
    // events unblocked, both entities no-longer-needed — the
    // original's LSPDNX_RELEASE_STOP recipe, plus the two
    // unwinds it leaves implicit), but on this port a released
    // mission pair does not reliably rejoin ambient driving on
    // its own: the driver sat in the released car indefinitely
    // (hardware, 2026-10-18). So the stop's last word is the
    // codebase's proven drive-away — the same DRIVE_WANDER the
    // flee path issues on its captured handles (the original's
    // call, 30.0 on DRIVINGMODE_AVOIDCARS) — issued AFTER the
    // release, so nothing runs after it that could clear it.
    // The fled end is excluded (the roll issues its own wander
    // on the same handles), as are towed/insurance (the driver
    // is out of the car there) and targetlost (the entities
    // may be gone). Custody (CUSTODY.md) adds one more
    // exclusion: a driver in a custody entry is never released
    // into traffic by the stop — custody owns his state, and
    // its own verbs (or booking) end it.
    if ((why == kStopLetGo || why == kStopSirenOff ||
         why == kStopAbandoned || why == kStopDuty) &&
        drvOk && vehOk && !s.orderedOut && !CustodyHasEntry(s.driver) &&
        g_sn.driveWander &&
        g_p2n.vehIn &&
        PED::GET_VEHICLE_PED_IS_IN(s.driver, false) == s.veh)
        TASK::TASK_VEHICLE_DRIVE_WANDER(s.driver, s.veh, 30.0f,
                                        786469); // AVOIDCARS
    // No lighting restore (§14 doctrine): the stop never engaged
    // anything, so there is nothing to give back — the stage, the
    // siren and the mute flag are exactly as the player left them,
    // on every end path, sirenoff included. (§11's re-light bug
    // died with the restore: there is no plugin-authored off->on
    // left to leak.)
    // The siren state being left behind, read back for the blip
    // baseline below: it is the player's own state, always. If
    // the read native is missing or the car is gone, fall back
    // to the bookkeeping: a sirenoff end means off; anything else
    // means the last tracked baseline.
    const bool officerOk = s.officerVeh &&
                           ENTITY::DOES_ENTITY_EXIST(s.officerVeh);
    // The baseline read, in the gate's units (DlsSirenGateState,
    // as at StopBegin): the sounding state, both DLS modes
    // (universal since 2026-11-13; only this baseline's units
    // moved — the siren-off cancel samples the effective/raw
    // state itself and is untouched).
    const bool leftSiren =
        officerOk && g_sn.sirenOn
            ? DlsSirenGateState(
                  s.officerVeh,
                  VEHICLE::IS_VEHICLE_SIREN_ON(s.officerVeh),
                  g_sn.sirenAudioOn &&
                      VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(
                          s.officerVeh))
            : (why == kStopSirenOff ? false : s.prevSiren);
    if (why == kStopLetGo) Notify("Traffic stop ended - driver released");
    if (why == kStopAbandoned) Notify("Traffic stop ended");
    if (why == kStopSirenOff) Notify("Traffic stop ended");
    StopLogEnd(StopEndReasonName(why), endName, endModel);
    s.phase = 0;
    s.veh = 0;
    s.driver = 0;
    s.blip = 0;
    s.officerVeh = 0;
    s.hardStop = false;
    s.retasked = false;
    s.sirenSeenOn = false;
    s.sirenOffChecks = 0;
    s.cpMode = kCpModeNone;
    s.followState = 0;
    s.parkKind = kParkCore;
    s.mimicForm = false;
    s.mimicSideLeft = false;
    s.hornHoldAt = 0;
    s.hornFired = false;
    s.personaSlot = -1;
    s.countedStopped = false;
    s.idRequested = false;
    s.ticketIssued = false;
    s.orderedOut = false;
    s.standoff = 0;
    s.standoffAt = 0;
    s.standoffSince = 0;
    s.impairRolled = false;
    s.impairBac = 0;
    s.impairDrugs = false;
    s.questionIdx = 0;
    s.askMask = 0;
    s.breathDone = false;
    s.swabDone = false;
    s.friskFound = false;
    s.friskItem = 0;
    s.vehRecRolled = false;
    s.vehInsValid = false;
    s.vehRegValid = false;
    s.offenceIdx = 0;
    s.offenceMask = 0;
    s.vehSearchedMask = 0;
    s.vehFoundMask = 0;
    for (int32_t i = 0; i < 5; ++i) s.vehAreaItem[i] = 0;
    // §11, kept as insurance under §14: re-prime the idle blip
    // edge detector to the state just left, and lock initiation
    // out briefly. The baseline is not maintained while a stop
    // is active, so without this the first idle ticks judge the
    // siren against a stale pre-stop value — in the restore era
    // the plugin's own restore could then read as a fresh blip
    // and latch a brand-new stop on the just-released car
    // ("re-lights my siren and resumes the traffic stop",
    // hardware 2026-10-18). The restore is gone now; the pair
    // still absorbs the player's own siren changes and readback
    // settling across the boundary. The idle branch keeps
    // tracking and re-acquiring through the lockout, so a
    // deliberate blip after it is seen clean.
    s.prevSiren = leftSiren;
    s.lockoutUntil = now + kStopLockoutMs;
    // Orphan sweep (StopBlipOrphanSweep): the end's last word
    // on blips. When this returns, the finished stop's blips
    // have had a second verified removal attempt in this same
    // end path, and every parked orphan from earlier stops
    // has had a fresh one — no stop blip's lifetime is left
    // to the janitor alone.
    StopBlipOrphanSweep(endedBlip, endedMark, endModel);
}

// ----- Persona hookup (section 16) --------------------------------------------
// Count this stop on the driver's persona: TimesStopped rises
// by exactly one at the stop's FIRST arrival at Stopped — the
// same arrival the scenario roll judges — and never again for
// this stop. Reposition arrivals re-roll the scenario (section
// 15) but do not re-count: one stop is one stop, however often
// the driver is moved within it. Flee or comply both count (the
// driver WAS stopped either way — the count runs before the
// roll, so a flee's teardown inside StopEnd cannot lose it),
// and a stop that never arrives (target lost mid-pull-over,
// abandoned) never counts. An unlinked stop (the pool was full
// at StopBegin) counts nothing and behaves exactly as before.
// The slot is re-validated against the driver handle before the
// write: since Gate D (G-06/07, 2026-10-28) a slot CAN be
// reclaimed once its ped no longer exists, so this check is
// load-bearing — on a mismatch the count is skipped, never
// written into another person's record.
void StopCountStopped() {
    Pullover& s = g_stop;
    if (s.countedStopped) return;
    s.countedStopped = true;
    if (s.personaSlot < 0 || s.personaSlot >= 16) return;
    PersonaRec& p = g_core.personas[s.personaSlot];
    if (!p.used || p.ped != s.driver) return;
    p.timesStopped += 1;
    RecMirrorStops(p); // the durable record counts it too
    g_core.dirty = true;
}

// ----- Scenario roll (section 15) ---------------------------------------------
// Once per arrival at Stopped (StopArrived and StopHardStop
// are the only entries into the stopped hold, so the
// resolution hooks both), the arrival is judged in the
// game's own shape (docs/STP-FLEE-SOURCE-PASS.md section 3,
// adopted by StarkillerVv's rulings of 2026-10-30):
// CONDITIONS FIRST, DICE LAST — the game never rolls "does
// this driver comply"; compliance is the absence of a flee
// trigger.
//
//   1. THE SHOOT GATE (conditions, no dice): the driver
//      CARRIES a firearm AND has a reason — the formula, as
//      reconciled by the 2026-10-30 design addition:
//      carries ∧ (¬licensed ∨ wanted ∨ felony-warrant). The
//      carry leg is the illegal-carry case (carries with no
//      valid firearm licence — itself the criminal-side
//      trait, see GeneratePersona); the wanted/warrant leg
//      reads the wanted state the stop already resolves:
//      his persona record's wanted flag, seeded at
//      generation, overlaid from the durable record,
//      written by pursuit / ALPR / callout outcomes since —
//      the same flag the ID readout and the interaction
//      layer read; the stop resolves ONE wanted state, and
//      a live felony warrant is that state (no second
//      lookup exists or is built). A licensed carrier is
//      never in the gate on the carry leg; he is in it via
//      the wanted leg exactly as any wanted driver is.
//      Carrying without a reason never shoots; a reason
//      without a firearm cannot.
//   2. WANTED -> FLEE BY CAR (deterministic, no dice): the
//      game's one police-specific driver behaviour
//      (CTaskReactToPursuit's shape: a pursued criminal
//      flees in his vehicle while the pursuit exists);
//      LSPDNX's analogue of "a pursuit exists" at stop time
//      is that same wanted state. This replaces probability
//      with the game's actual condition.
//   3. THE RESIDUAL DICE (the only probability left): for
//      the ordinary, non-wanted driver the game provides NO
//      flee trigger and NO number — unprovoked flight from
//      a lawful stop does not exist in its model. The 3%
//      kept here is INVENTED, StarkillerVv's figure
//      (2026-10-30), labelled as such wherever it is
//      carried: 3% total, split 2.4% car / 0.6% foot by the
//      game's vehicle-first shape (a seated driver's flee
//      IS in-vehicle in every game system that models it).
//      It supersedes the inherited flat 10% (7 car / 3 foot)
//      the original LSPDNX carried — and the old
//      comment's framing ("no source concretely supports a
//      driver-factor modifier"), which the source pass
//      superseded: the game source DOES support driver
//      factors (the armament rule, personality weights,
//      wanted state); conditions 1-2 are them.
//
// Every arrival re-resolves: initial pull-over, hold-horn /
// marker repositions and the follow endpoint alike (the
// original re-rolled per arrival the same way). Nothing
// resolves while Follow or Mimic are driving the car (no
// parking arrival occurs under them), and nothing during a
// fleet test. The aiming/surrender moment is NOT judged
// here — it belongs to the walk-up, owned by the custody
// Detain / Arrest verbs, exactly as before. No
// backup-presence modifier is applied (the note proposes
// none: the game's group modifier raises FIGHT weight for
// grouped peds and grounds nothing for a lone driver).
//
// Fail closed to Comply: without the RNG or either flee task
// family, the arrival proceeds exactly as it did before the
// roll existed — a missing native can never strand a stop,
// and no condition is judged either (the flee-car execution
// the wanted branch needs rides the same wander task), so
// an unprobed build judges nothing and complies. Every
// arrival leaves exactly one EV_SCENARIO journal event.
//
// A flee ends the stop through the normal funnel with the
// reason kStopFled: the scenario line is logged, the feed
// posts its line, StopEnd tears down ALL stop state and
// both blips per the section 13 invariant, and only THEN is
// the flee task issued, on handles captured before the
// teardown — the original's own release ordering. The
// resolution and both flee paths write NOTHING to the
// officer's lighting (section 14 doctrine), and no wanted
// LEVEL is written here either: the Pursuit phase owns
// wanted state from the latch.

// ----- The shoot outcome (section 15 addition, 2026-10-30) -------------------
// StarkillerVv's addition, as corrected in his rulings —
// docs/FLEE-COMPLIANCE-REPORT.md carries the decision table
// in order. The gate is the formula above —
// carries ∧ (¬licensed ∨ wanted ∨ felony-warrant) — no dice
// on the gate itself, so a clean persona at a clean stop can
// NEVER produce it; it is rare by multiplication (the carry
// share of personas times the reason share), by design.
//
// The CARRY leg reads the persona's firearm traits, stamped
// at generation in the tree's own seed-trait idiom (traits
// here are seed residues — PersonaSeedCarries /
// PersonaSeedFirearmLicensed beside RecDob; the fields on
// the record are their one generation pass, and no durable
// store carries them because the seed is the record's key).
// "Armed to match": at resolution the driver is GIVEN the
// firearm (the tree's proven give — callouts'
// CalloutGiveWeapon arguments) — before the gate fires he
// carries nothing in the world; the persona said he would.
//
// When the gate fires, ONE draw on the named split decides
// the branch (ScenarioShootBranch; kShootCarSharePct is the
// constant — car share > 50% per correction 2: car fire is
// the MAIN branch):
//   CAR (main): he breaks and flees by car through the
//     shipped flee-car funnel, and DURING THE PURSUIT fires
//     from the moving car at the pursuing officer/units —
//     0.3's behaviour is the model (clarification 3: the
//     fire happens while fleeing, not at the stopped
//     window). The pursuit owns the fire: the gated state
//     crosses at the latch (PursuitAdoptCarFire) and
//     backup_pursuit.cpp's car-fire tick runs a
//     TASK_DRIVE_BY underneath the flee drive task for the
//     pursuit's whole life.
//   FOOT (minority): he gets out, fires on foot
//     (TASK_SHOOT_AT_ENTITY), then breaks into the shipped
//     flee-foot funnel — supervised by the small sequence
//     machine below, because the stop has already ended and
//     the beats still need an owner.
//   STANDOFF (minority): he gets out, raises the weapon and
//     HOLDS his aim on the officer (TASK_AIM_GUN_AT_ENTITY —
//     the felony stop's own aim call), firing nothing. The
//     stop stays LIVE and the standoff is supervised on the
//     stop side (StopStandoffTick below). FIRST SHOT IS
//     EVENT-DRIVEN — no dice anywhere: if the officer, the
//     partner or a backup unit fires first, he returns fire
//     (TASK_COMBAT_PED, callouts' combat call — the combat
//     task then owns whether he stands or breaks, the
//     game's own division). If nobody fires, the no-shot
//     exits: the officer closing inside the reaction's own
//     2 m submits him (the detain presentation —
//     TASK_HANDS_UP — after which the shipped Detain/Arrest
//     verbs land on him as on any ordered-out driver), a
//     custody claim at any point ends the standoff into
//     custody's ownership outright, and the bounded hold
//     window expiring breaks him into the flee-foot funnel.
// The journal point is the RESOLUTION, here at the stop:
// EV_SCENARIO a = 3 with the branch named in the scenario
// log line (scenario=shoot car / foot / standoff) — the car
// branch executes later, inside the pursuit, but the
// outcome was decided here, and the journal's
// one-event-per-arrival invariant leaves it no second home.
//
// Reporting semantics (post-v0.9 audit fix, 2026-10-30 —
// docs/FLEE-REPORTING-FIX-REPORT.md): the journal and the
// scenario log line record the OUTCOME DECIDED here — that
// is api.h's documented meaning for EV_SCENARIO ("a =
// outcome"), so both stay at the resolution. The FEED is a
// different record: a shots-fired line posts only when
// firing has been OBSERVED, never at selection and never at
// task issuance. Car branch: the plain flee line posts at
// selection (as at every flee-by-car), and the pursuit-side
// watch (backup_pursuit.cpp's PursuitCarFireObserveTick)
// posts the shots-fired line at first observation, the
// stations record closing the window either way (shots
// observed / shots never observed). Foot branch: the
// sequence's fire window polls the same witness
// (IS_PED_SHOOTING — the native the standoff's first-shot
// watch below and the pursuit's level engine already
// trust) and posts only on observation. The standoff's
// return-fire line needed no correction: it already posts
// only behind an OBSERVED first shot (a firer's
// IS_PED_SHOOTING, or the driver's own damage record).

// The firearm the gate arms him with: WEAPON_PISTOL — in
// Deadly Weapons' own table (panicIgnore = false), so the
// auto-panic attribution names it outright, and the (0,0)
// any-weapon fallback would catch it regardless.
constexpr uint32_t kScenarioWeapon = 0x1B06D571u;
// (The firearm traits the gate reads — carries and the
// licence — are defined with the persona seed derivations:
// PersonaSeedCarries / PersonaSeedFirearmLicensed in
// records_computelink.cpp, declared in core.h.)
// The residual dice (INVENTED — no game trigger, no game
// number; StarkillerVv's 3% of 2026-10-30): per-mille bands
// on a 0..1000 draw — an integer-percent draw cannot split
// 2.4 / 0.6. Named so the rate tunes in ONE place.
constexpr int32_t kScenarioResidualCarPerMille = 24;  // 2.4%
constexpr int32_t kScenarioResidualFootPerMille = 6;  // 0.6%
constexpr int32_t kScenarioResidualTotalPerMille =
    kScenarioResidualCarPerMille +
    kScenarioResidualFootPerMille; // 30 = 3%
int32_t ScenarioClassify(bool wanted, bool carries,
                         bool licensed) {
    // The gate, in the design addition's exact formula:
    //   carries ∧ (¬licensed ∨ wanted ∨ felony-warrant)
    // — the felony-warrant leg reads the same resolved
    // wanted state as the wanted leg (the stop resolves one
    // wanted state), so `wanted` carries both disjuncts.
    if (carries && (!licensed || wanted)) return kScenarioShoot;
    if (wanted) return kScenarioFleeVeh;
    return kScenarioComply; // no condition fired: residual
}
int32_t ScenarioResidualOutcome(int32_t draw) {
    if (draw < kScenarioResidualCarPerMille)
        return kScenarioFleeVeh;
    if (draw < kScenarioResidualTotalPerMille)
        return kScenarioFleeFoot;
    return kScenarioComply;
}
int32_t ScenarioShootBranch(int32_t draw) {
    if (draw < kShootCarSharePct) return kShootBranchCar;
    if (draw < kShootCarSharePct + kShootFootSharePct)
        return kShootBranchFoot;
    return kShootBranchStandoff;
}
bool FriskFirearmFind(int32_t carries, int32_t licensed,
                      bool rollSucceeded) {
    // The discovery decision, in the design's exact terms:
    // an unlicensed carrier whose pat-down succeeds is found
    // with his firearm. Wanted state is NOT an input — the
    // frisk treats wanted and clean unlicensed carriers
    // identically, as shipped.
    return carries != 0 && licensed == 0 && rollSucceeded;
}
// The flee-exit gate (F5 remedy): precedence is the safety
// order — a dead / gone ped or a custody claim stops the
// sequence outright (custody first of all: the remedy never
// overrides an arrest, not even on the beat the exit
// confirms or the window expires); a confirmed exit issues
// the flee; the window expiring still seated issues it
// degraded; otherwise the sequence waits.
int32_t FleeExitGate(bool alive, bool custody, bool out,
                     int32_t elapsedMs, int32_t timeoutMs) {
    if (!alive || custody) return kExitGateStop;
    if (out) return kExitGateFlee;
    if (elapsedMs >= timeoutMs) return kExitGateFleeLate;
    return kExitGateWait;
}
// Arm the driver to match his persona (the gate's second
// half): the tree's proven give, callouts' CalloutGiveWeapon
// arguments (250 rounds, not forced into hand, equipped).
// Only ever called at a shoot resolution, on the stop's own
// driver, before any funnel runs.
void StopScenarioArmDriver(Ped drv) {
    if (!g_sn.giveWeapon) return;
    WEAPON::GIVE_WEAPON_TO_PED(drv, kScenarioWeapon, 250, false,
                               true);
}
// Flee by car, executed: the stop funnel, then the flee task,
// then the pursuit latch — the shipped order, factored out
// of the roll so the wanted branch, the residual draw, the
// shoot outcome's car branch and a degraded shoot all run
// the one path. Returns the latch's verdict (the car-fire
// hand-over needs it).
bool StopScenarioFleeCar(Ped drv, Vehicle veh, int32_t fleeSlot) {
    StopEnd(kStopFled);
    if (drv && veh && ENTITY::DOES_ENTITY_EXIST(drv) &&
        ENTITY::DOES_ENTITY_EXIST(veh)) {
        // TASK_VEHICLE_DRIVE_WANDER at 30.0 on
        // DRIVINGMODE_AVOIDCARS (786469): the original's only
        // flee call (traffic.sc's hidden-reveal flee, line 534)
        // — the same call at 20-45 fills its callouts' fleeing
        // drivers.
        TASK::TASK_VEHICLE_DRIVE_WANDER(drv, veh, 30.0f, 786469);
        // Pursuit latch point 1 (PURSUIT.md): the pursuit
        // ADOPTS the fleeing pair the roll just tasked —
        // disposes its own starting cleanup/tasks (it owns
        // nothing yet), fills its ack/gates/publisher frame,
        // and Backup's beat takes over the chase from here.
        // PUR-02: a latch against a live STOP-born pursuit
        // joins it as another suspect; a refused latch (a
        // callout pursuit live, slots full) leaves a plain
        // wander flee exactly as before.
        return PursuitStartFromStop(drv, veh, fleeSlot);
    }
    return false;
}
// The flee-foot sequence's arming (defined with its
// machine below, beside the shoot-foot sequence; both
// scenario funnels are its callers).
void StopFleeFootArm(Ped drv, Vehicle veh);
// Flee on foot, executed: the stop funnel, then the
// exit-confirmed sequence. The leave call is the original's
// driver-out order (traffic.sc's LSPDNX_TRAFFIC_ORDER_OUT,
// default flags); the flee call is its callouts' own
// foot-flee, argument for argument (TASK_SMART_FLEE_PED
// (ped, PLAYER_PED_ID(), 100.0, -1, FALSE, FALSE)) — but
// the two are NOT issued as a pair, and never could be:
// every scripted task reaches the ped as a queued
// CEventScriptCommand, and a second delivery flushes the
// first's still-queued event before the ped's next
// intelligence update (CScriptPeds::GivePedScriptedTask —
// the F5 finding), so the shipped back-to-back pair always
// discarded the leave and left a still-seated driver to
// smart flee's own vehicle-vs-foot start decision — for
// vehicle-capable drivers, he simply drove off under a
// fleefoot journal entry. The tasks are therefore issued
// one at a time under supervision: StopEnd runs (its fled
// end issues no task to the driver — the seated release is
// excluded for kStopFled, and its CLEAR_PED_TASKS is
// synchronous), then the sequence arms: the leave alone,
// and the flee only once the supervisor's exit poll sees
// him out of the car (or the bounded window expires — the
// degradation is documented at StopFleeFootTick). The car
// stays where it stopped; StopEnd already released it with
// the stop's teardown, and the game despawns it normally.
void StopScenarioFleeFoot(Ped drv, Vehicle veh) {
    StopEnd(kStopFled);
    if (drv && ENTITY::DOES_ENTITY_EXIST(drv))
        StopFleeFootArm(drv, veh);
}
// The shoot-then-flee sequence's arming (defined with its
// machine below the roll; the roll is its only caller).
void StopShootFootArm(Ped drv, Vehicle veh);
// Returns true when the arrival's ordinary course is
// consumed — the driver fled (the stop ended inside StopEnd)
// or a standoff began (the stop continues, in the standoff
// state) — and the caller must not announce the arrival or
// touch the stop's course afterwards.
bool StopScenarioRoll() {
    Pullover& s = g_stop;
    if (FleetTestActive()) return false;
    if (!g_sn.randomInt || !g_sn.driveWander || !g_sn.smartFlee ||
        !g_sn.leaveVeh) {
        StopLogCp("scenario=comply (unprobed)");
        PushEvent(LxApi::EV_SCENARIO, kScenarioComply,
                  int32_t(s.driver));
        return false;
    }
    // The stop's own resolved truths, validated the
    // StopCountStopped way (slot in range, record used, the
    // record ready, the record's ped IS this driver): wanted
    // is the persona's flag; carries and the firearm licence
    // are the persona's firearm fields (stamped at
    // generation from the seed). An unlinked or
    // not-yet-generated persona reads clean — no condition
    // can fire on a driver the stop doesn't know.
    bool wanted = false, carries = false, licensed = false;
    if (s.personaSlot >= 0 && s.personaSlot < 16) {
        const PersonaRec& p = g_core.personas[s.personaSlot];
        if (p.used && p.ready && p.ped == s.driver) {
            wanted = p.wanted != 0;
            carries = p.carries != 0;
            licensed = p.firearmLicensed != 0;
        }
    }
    // Captured before any funnel runs (the section 13
    // invariant: StopEnd zeroes the stop).
    const Ped drv = s.driver;
    const Vehicle veh = s.veh;
    const int32_t fleeSlot = s.personaSlot;
    const int32_t gate = ScenarioClassify(wanted, carries, licensed);
    if (gate == kScenarioShoot) {
        // THE SHOOT OUTCOME. Degradation, stated once: the
        // gate fired (he carries, and a reason stands), but
        // a branch whose natives are unprobed cannot be
        // executed — it degrades to the deterministic
        // flee-by-car the wanted branch runs, journalled as
        // what actually happened (a = 1), never as a shoot
        // outcome that did not occur. (On the carry leg
        // alone — unlicensed, not wanted — the same
        // flee-by-car carries him: it is the only flee the
        // funnel offers a seated driver whose shoot branch
        // cannot run.)
        const bool shootProbed = g_sn.giveWeapon;
        const int32_t branch =
            shootProbed
                ? ScenarioShootBranch(
                      MISC::GET_RANDOM_INT_IN_RANGE(0, 100))
                : -1;
        if (!shootProbed ||
            (branch == kShootBranchFoot && !g_sn.shootAt) ||
            (branch == kShootBranchStandoff && !g_sn.aimGun)) {
            StopLogCp("scenario=fleeveh (shoot unprobed)");
            PushEvent(LxApi::EV_SCENARIO, kScenarioFleeVeh,
                      int32_t(drv));
            Notify("Driver fled!");
            StopScenarioFleeCar(drv, veh, fleeSlot);
            return true;
        }
        PushEvent(LxApi::EV_SCENARIO, kScenarioShoot, int32_t(drv));
        StopScenarioArmDriver(drv);
        if (branch == kShootBranchCar) {
            StopLogCp("scenario=shoot car");
            // Only the flee is claimed at selection (audit
            // Finding 1): the shots-fired line is the
            // pursuit observation watch's to post, at first
            // observed firing — if the latch fails or the
            // drive-by never fires, no shots claim is made.
            Notify("Driver fled!");
            if (StopScenarioFleeCar(drv, veh, fleeSlot))
                PursuitAdoptCarFire(drv);
            else
                StopLogCp("scenario=shoot car (no pursuit "
                          "latch - fire unowned)");
            return true;
        }
        if (branch == kShootBranchFoot) {
            StopLogCp("scenario=shoot foot");
            StopEnd(kStopFled);
            StopShootFootArm(drv, veh);
            return true;
        }
        // The standoff: the stop stays alive. orderedOut is
        // the branch's own order — it suspends the re-seat
        // guard and opens the ped context / Stop The Ped
        // page on him, so the shipped interaction set (Detain
        // / Arrest included) reaches him exactly as it
        // reaches an ordered-out driver. His weapon-damage
        // record is cleared at the start so the supervision's
        // damaged-by reading can only mean a shot taken
        // DURING the standoff.
        StopLogCp("scenario=shoot standoff");
        Notify("Driver aiming a weapon!");
        s.orderedOut = true;
        s.standoff = 1;
        s.standoffSince = MISC::GET_GAME_TIMER();
        s.standoffAt = s.standoffSince;
        if (g_sn.dmgClear)
            WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE(drv);
        if (veh && ENTITY::DOES_ENTITY_EXIST(veh))
            TASK::TASK_LEAVE_VEHICLE(drv, veh, 0);
        return true;
    }
    if (gate == kScenarioFleeVeh) {
        // Wanted: flee by car, deterministic — no dice.
        StopLogCp("scenario=fleeveh (wanted)");
        PushEvent(LxApi::EV_SCENARIO, kScenarioFleeVeh,
                  int32_t(drv));
        Notify("Driver fled!");
        StopScenarioFleeCar(drv, veh, fleeSlot);
        return true;
    }
    // The residual dice (INVENTED 3%, split 2.4 / 0.6): the
    // per-mille draw the split's granularity needs.
    const int32_t outcome = ScenarioResidualOutcome(
        MISC::GET_RANDOM_INT_IN_RANGE(0, 1000));
    if (outcome == kScenarioComply) {
        StopLogCp("scenario=comply");
        PushEvent(LxApi::EV_SCENARIO, kScenarioComply, int32_t(drv));
        return false;
    }
    if (outcome == kScenarioFleeVeh) {
        StopLogCp("scenario=fleeveh");
        PushEvent(LxApi::EV_SCENARIO, kScenarioFleeVeh,
                  int32_t(drv));
        Notify("Driver fled!");
        StopScenarioFleeCar(drv, veh, fleeSlot);
        return true;
    }
    StopLogCp("scenario=fleefoot");
    PushEvent(LxApi::EV_SCENARIO, kScenarioFleeFoot, int32_t(drv));
    Notify("Driver fled!");
    StopScenarioFleeFoot(drv, veh);
    return true;
}
// ----- Shoot-then-flee sequence (section 15 addition) -------------------------
// The foot branch's beats need an owner after the stop has
// ended (the funnel runs at resolution; the exit, the shots
// and the flee are seconds apart), so the branch arms this
// small file-scope machine — the StopServiceTick shape (a
// departing responder finishing after its stop has ended),
// ticked every frame from PulloverTick through
// StopScenarioTick. One sequence at a time: a stop is a
// singleton, and the sequence's few seconds are shorter than
// any new stop's road to its own arrival.
struct StopShootFootSeq {
    bool active = false;
    Ped ped = 0;
    Vehicle veh = 0;
    Ped officer = 0;
    int32_t stage = 0; // 0 exiting, 1 the fire window running
    int32_t at = 0;    // stage entry time
    // Stage 1: firing observed (the audit fix's witness —
    // the shots-fired line posts on this, never on issuance).
    bool shotsSeen = false;
};
StopShootFootSeq g_shootFoot;
constexpr int32_t kShootFootExitTimeoutMs = 3500;
constexpr int32_t kShootFootFireMs = 2500;  // the shoot task's Time
constexpr int32_t kShootFootSettleMs = 750; // margin past it
void StopShootFootArm(Ped drv, Vehicle veh) {
    Ped officer = 0;
    PlayerReady(officer);
    g_shootFoot.active = true;
    g_shootFoot.ped = drv;
    g_shootFoot.veh = veh;
    g_shootFoot.officer = officer;
    g_shootFoot.stage = 0;
    g_shootFoot.at = MISC::GET_GAME_TIMER();
    g_shootFoot.shotsSeen = false;
    if (veh && ENTITY::DOES_ENTITY_EXIST(veh))
        TASK::TASK_LEAVE_VEHICLE(drv, veh, 0);
}
void StopShootFootFlee() {
    // The flee issuance alone. On the confirmed path he is
    // already out (stage 0's exit poll saw him clear), so
    // smart flee's start takes its on-foot branch. On the
    // timeout path he is still seated, and nothing here
    // guarantees the exit: tasks cannot be sequenced by
    // issuing them back-to-back (a later script-task
    // delivery flushes an earlier one still queued — the
    // F5 finding), so no leave is paired with this call;
    // the seated smart flee decides vehicle-vs-foot at its
    // own start and may drive. That is the documented
    // degradation the timeout accepts — not a guaranteed
    // foot flee.
    StopShootFootSeq& q = g_shootFoot;
    if (q.ped && ENTITY::DOES_ENTITY_EXIST(q.ped) &&
        g_sn.smartFlee) {
        Ped officer = q.officer;
        if (!officer || !ENTITY::DOES_ENTITY_EXIST(officer))
            PlayerReady(officer);
        if (officer)
            TASK::TASK_SMART_FLEE_PED(q.ped, officer, 100.0f, -1,
                                      false, false);
    }
    q.active = false;
}
void StopShootFootTick(int32_t now) {
    StopShootFootSeq& q = g_shootFoot;
    if (!q.active) return;
    if (!q.ped || !ENTITY::DOES_ENTITY_EXIST(q.ped) ||
        PED::IS_PED_DEAD_OR_DYING(q.ped, true)) {
        q.active = false;
        return;
    }
    // Custody owns him the beat an entry exists (a tackle
    // mid-sequence): the sequence stands down and issues
    // nothing more.
    if (CustodyHasEntry(q.ped)) {
        q.active = false;
        return;
    }
    if (q.stage == 0) {
        const bool out =
            g_p2n.inAnyVeh && !PED::IS_PED_IN_ANY_VEHICLE(q.ped, false);
        if (!out && now - q.at < kShootFootExitTimeoutMs) return;
        if (out && g_sn.shootAt && q.officer &&
            ENTITY::DOES_ENTITY_EXIST(q.officer) &&
            !PED::IS_PED_DEAD_OR_DYING(q.officer, true)) {
            // FIRING_TYPE_DEFAULT (0): the game's plain aimed
            // shot — the duration is the task's own Time.
            // Issuance proves nothing about a bullet fired
            // (audit Finding 2): no line posts here — stage 1
            // watches for observed firing and posts then.
            TASK::TASK_SHOOT_AT_ENTITY(q.ped, q.officer,
                                       kShootFootFireMs, 0);
            q.stage = 1;
            q.at = now;
            return;
        }
        // Still seated at the timeout, or nobody to shoot at:
        // the branch degrades to the plain flee it was always
        // going to become.
        StopLogCp("scenario=shoot foot (no shots - fled)");
        Notify("Driver fled!");
        StopShootFootFlee();
        return;
    }
    // Stage 1: the fire window runs, then he breaks. The
    // shots-fired line is observation-gated (audit Finding
    // 2): this tick runs every frame, so the witness —
    // IS_PED_SHOOTING, the standoff watch's own native — is
    // polled at frame rate on the one firing ped, inside the
    // window the task already has. The window's bounds do
    // not move for the watch: observed or not, he breaks at
    // the same beat he always did, and an unobserved window
    // closes with no shots claim ever posted.
    if (!q.shotsSeen && g_sn.isShooting &&
        PED::IS_PED_SHOOTING(q.ped)) {
        q.shotsSeen = true;
        Notify("Shots fired!");
        StopLogCp("scenario=shoot foot (shots observed)");
    }
    if (now - q.at >= kShootFootFireMs + kShootFootSettleMs) {
        if (!q.shotsSeen)
            StopLogCp("scenario=shoot foot (shots unobserved)");
        Notify("Driver fled!");
        StopShootFootFlee();
    }
}
// ----- Flee-foot exit sequence (F5 remedy, 2026-10-30) ------------------------
// The plain flee-foot outcome's beats need the same
// outliving owner the shoot branch's do: the funnel runs
// StopEnd FIRST (the stop is gone, g_stop zeroed), and the
// exit it must wait for takes a second or two past that.
// So the sequence is a file-scope machine of the
// StopShootFootSeq shape, ticked every frame from
// PulloverTick through StopScenarioTick — it is not stop
// state and StopEnd cannot tear it down. One sequence at a
// time, on the shoot machine's own argument: a stop is a
// singleton, and the window is 3.5 s. The decision per
// beat is the shared pure gate (FleeExitGate, above):
// custody / death / disappearance stop it issuing nothing;
// a confirmed exit issues the flee; the window expiring
// still seated issues it degraded.
struct StopFleeFootSeq {
    bool active = false;
    Ped ped = 0;
    Vehicle veh = 0;
    Ped officer = 0;
    int32_t at = 0; // arm time (the leave's issue time)
};
StopFleeFootSeq g_fleeFoot;
// The bounded window: the existing 3,500 ms exit precedent
// — kShootFootExitTimeoutMs, the shoot-foot sequence's
// budget for this same exit.
constexpr int32_t kFleeFootExitTimeoutMs = 3500;
void StopFleeFootArm(Ped drv, Vehicle veh) {
    Ped officer = 0;
    PlayerReady(officer);
    g_fleeFoot.active = true;
    g_fleeFoot.ped = drv;
    g_fleeFoot.veh = veh;
    g_fleeFoot.officer = officer;
    g_fleeFoot.at = MISC::GET_GAME_TIMER();
    // The leave, ALONE: nothing else in this frame issues a
    // scripted task to the driver after this call (the arm
    // is the funnel's last act), so the queued leave event
    // is the only script-command event he carries into his
    // next intelligence update — it cannot be flushed by a
    // sibling issue, and the flee is not issued until a
    // later tick's poll resolves, long after the leave has
    // been processed.
    if (veh && ENTITY::DOES_ENTITY_EXIST(veh))
        TASK::TASK_LEAVE_VEHICLE(drv, veh, 0);
}
void StopFleeFootTick(int32_t now) {
    StopFleeFootSeq& q = g_fleeFoot;
    if (!q.active) return;
    const bool alive = q.ped && ENTITY::DOES_ENTITY_EXIST(q.ped) &&
                       !PED::IS_PED_DEAD_OR_DYING(q.ped, true);
    // Custody owns him the beat an entry exists (a tackle
    // mid-exit): read BEFORE the exit poll and the timeout,
    // so a claim on any beat of the window — including the
    // beat the exit confirms or the window expires — ends
    // the sequence with the flee never issued: the remedy
    // does not override an arrest.
    const bool custody = alive && CustodyHasEntry(q.ped);
    const bool out = alive && !custody && g_p2n.inAnyVeh &&
                     !PED::IS_PED_IN_ANY_VEHICLE(q.ped, false);
    const int32_t gate = FleeExitGate(alive, custody, out,
                                      now - q.at,
                                      kFleeFootExitTimeoutMs);
    if (gate == kExitGateWait) return;
    q.active = false;
    if (gate == kExitGateStop) {
        if (custody)
            StopLogCp("scenario=fleefoot (exit aborted - "
                      "custody claim)");
        return; // death / disappearance stand down silently,
                // as the shoot-foot sequence's do
    }
    // TIMEOUT DEGRADATION, stated plainly: when the gate
    // reads kExitGateFleeLate he is STILL SEATED at the
    // window's expiry. The flee is issued anyway — a live
    // escape beats a suspect stranded in a released car
    // with no task — and smart flee's own start then
    // decides vehicle-vs-foot on the seat he is in: it may
    // choose vehicle escape. The fallback is NOT a
    // guaranteed foot flee; the stations line below records
    // which path ran, at a glance.
    if (g_sn.smartFlee) {
        Ped officer = q.officer;
        if (!officer || !ENTITY::DOES_ENTITY_EXIST(officer))
            PlayerReady(officer);
        if (officer)
            TASK::TASK_SMART_FLEE_PED(q.ped, officer, 100.0f,
                                      -1, false, false);
    }
    StopLogCp(gate == kExitGateFlee
                  ? "scenario=fleefoot (exit confirmed)"
                  : "scenario=fleefoot (exit timeout - vehicle "
                    "escape possible)");
}
// ----- Aim standoff supervision (section 15 addition) -------------------------
// Conditions, never chances (the pass's idiom; the reference
// numbers are the game's own aimed-at reaction —
// docs/STP-FLEE-SOURCE-PASS.md sections 1.3 / 2.4): a
// bounded hold window, and the reaction's own 2 m close
// range as the submit distance.
constexpr int32_t kStandoffHoldMs = 12000;
constexpr float kStandoffSubmitDist = 2.0f;
bool StopStandoffActive() { return g_stop.standoff != 0; }
void StopStandoffEnd() { // state only — exits own the tasks
    Pullover& s = g_stop;
    s.standoff = 0;
    s.standoffAt = 0;
    s.standoffSince = 0;
}
void StopStandoffTick(Ped officer, bool ready, int32_t now) {
    Pullover& s = g_stop;
    if (s.standoff == 0 || s.phase != 2) return;
    if (now - s.standoffAt < kStopSuperviseMs) return;
    s.standoffAt = now;
    const Ped drv = s.driver;
    if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv) ||
        PED::IS_PED_DEAD_OR_DYING(drv, true)) {
        // Gone or down: nothing to supervise (the stop's own
        // target-lost path ends the stop on its next beat).
        StopStandoffEnd();
        return;
    }
    // Custody owns him the beat an entry exists — Detain,
    // Arrest, the tackle: the standoff stands down and
    // custody's own tasking (already issued by the verb) owns
    // the ped from here. Nothing is cleared — clearing would
    // fight the verb's tasks.
    if (CustodyHasEntry(drv)) {
        StopStandoffEnd();
        return;
    }
    if (!ready || !officer) return; // the beats resume when he is
    // FIRST SHOT, watched on every beat of both stages (he has
    // the gun in hand from the exit on): a shot answer
    // outranks every no-shot exit on the same beat.
    Ped shooter = 0;
    if (g_sn.isShooting && PED::IS_PED_SHOOTING(officer))
        shooter = officer;
    if (!shooter) {
        Ped crew = 0;
        if (BackupCrewShooting(crew)) shooter = crew;
    }
    if (!shooter && g_sn.damagedByWeapon &&
        WEAPON::HAS_PED_BEEN_DAMAGED_BY_WEAPON(drv, 0, 0))
        // A round already found him between polls (the record
        // was cleared at the standoff's start, so this can
        // only be a shot taken during it): the officer is the
        // answer's target when no firer was caught in the act.
        shooter = officer;
    if (shooter) {
        // Return fire: callouts' combat call, verbatim
        // arguments — the combat task owns him now (whether
        // he stands and fights or breaks is the task's own
        // business, the game's division); the standoff ends.
        StopLogCp("standoff=return fire");
        Notify("Shots fired!");
        StopStandoffEnd();
        if (g_sn.combatPed)
            TASK::TASK_COMBAT_PED(drv, shooter, 0, 16);
        return;
    }
    if (s.standoff == 1) {
        // Exiting: the leave task owns him until he stands
        // clear (the section 18 code's own out test).
        if (!StopDriverOut()) {
            if (now - s.standoffSince > kShootFootExitTimeoutMs) {
                // He never got out (a blocked door, a wedged
                // car): the branch cannot hold from a seat —
                // degrade to the flee-by-car his wanted state
                // already earned, through the one funnel.
                StopLogCp("standoff=fled car (no exit)");
                Notify("Driver fled!");
                StopScenarioFleeCar(drv, s.veh, s.personaSlot);
            }
            return;
        }
        s.standoff = 2; // the aim goes up on this same beat
    }
    // NO-SHOT EXITS. The officer closing inside the reaction's
    // own 2 m: he submits — the detain presentation (custody's
    // hands-up call: driver, -1 duration, the officer faced,
    // -1, reserved 0), after which the shipped Detain/Arrest
    // verbs land on him exactly as on any ordered-out driver.
    // The stop stays live and orderedOut stays set; once the
    // state clears, the hold's ped form keeps him standing.
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(drv, false);
    const Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, false);
    if (StopDist2D(dp, op) <= kStandoffSubmitDist) {
        StopLogCp("standoff=submit");
        StopStandoffEnd();
        if (g_cun.handsUp)
            TASK::TASK_HANDS_UP(drv, -1, officer, -1, 0);
        return;
    }
    // The bounded hold expires with nobody fired and the
    // officer not closed: he breaks and runs, through the
    // shipped flee-foot funnel (no second EV_SCENARIO — the
    // arrival's one event already stands).
    if (now - s.standoffSince >= kStandoffHoldMs) {
        StopLogCp("standoff=fled (hold expired)");
        Notify("Driver fled!");
        StopScenarioFleeFoot(drv, s.veh);
        return;
    }
    // HOLD: the felony stop's own aim maintenance — re-issue
    // on the supervision beat (its guards re-task at the same
    // 1000 ms; a single long issue could die silently with
    // nothing watching it).
    if (g_sn.aimGun)
        TASK::TASK_AIM_GUN_AT_ENTITY(drv, officer, 1000, false);
}
// The scenario machines' per-frame entry (PulloverTick calls
// it in every phase, beside the stop's own services): the
// shoot-then-flee sequence outlives its stop by design, the
// standoff lives inside one.
void StopScenarioTick(Ped ped, bool ready, int32_t now) {
    StopShootFootTick(now);
    StopFleeFootTick(now);
    if (g_stop.phase == 2 && g_stop.standoff != 0)
        StopStandoffTick(ped, ready, now);
}
// LSPDFR's hard-stop fallback, entered from supervision or the
// timeout: the car is forced to a halt where it sits and the stop
// moves to the stopped hold — the driver stays seated (the hold
// below keeps him there), the stop does not end.
void StopHardStop() {
    Pullover& s = g_stop;
    s.hardStop = true;
    if (g_sn.fwdSpeed) VEHICLE::SET_VEHICLE_FORWARD_SPEED(s.veh, 0.0f);
    if (g_sn.tempAct)
        TASK::TASK_VEHICLE_TEMP_ACTION(s.driver, s.veh, kTempActWait,
                                       10000);
    s.phase = 2;
    s.holdAt = MISC::GET_GAME_TIMER();
    // A forced halt at the follow endpoint still counts as parked
    // there (section 12): the follow loop settles.
    if (s.cpMode == kCpModeFollow && s.parkKind == kParkBehind)
        s.followState = 2;
    // A forced halt is still an arrival at Stopped (section 15):
    // the roll runs before the arrival is announced, so a fleeing
    // driver never first hears "Vehicle stopped". The persona
    // count (section 16) runs first of all, so a flee counts too.
    StopCountStopped();
    if (StopScenarioRoll()) return; // arrival consumed (fled, or
                                    // a standoff began)
    Notify("Vehicle stopped");
}

void StopArrived() {
    Pullover& s = g_stop;
    s.phase = 2;
    s.holdAt = MISC::GET_GAME_TIMER();
    if (s.cpMode == kCpModeFollow && s.parkKind == kParkBehind)
        s.followState = 2; // parked at the follow endpoint
    // The persona count (section 16) and the scenario roll
    // (section 15): once per arrival at Stopped, before the
    // arrival is announced — the count first, so a flee counts.
    StopCountStopped();
    if (StopScenarioRoll()) return; // arrival consumed (fled, or
                                    // a standoff began)
    Notify("Vehicle stopped");
}

// The original's little marker (traffic.sc LSPDNX_FOCUS_MARKER_TICK,
// drawn from its main loop while a stop lives): a small white flat
// arrow, upside down, semi-transparent, 2.2 m over the target — the
// vehicle while the driver is in it, the ped if he ever is not.
// Every argument is the original's call, verbatim.
void StopDrawMarker() {
    Pullover& s = g_stop;
    if (!g_sn.drawMarker || !g_sn.offset) return;
    Entity tgt = s.veh;
    // Over the ped once he is out of any vehicle (the marker is
    // the stop's tell — section 21.8's primitive: "in the stop
    // car" cannot be asked of GET_VEHICLE_PED_IS_IN on this
    // port; a driver in a DIFFERENT vehicle cannot occur inside
    // a live stop, so not-in-any is the same question here).
    if (g_p2n.inAnyVeh && !PED::IS_PED_IN_ANY_VEHICLE(s.driver, false))
        tgt = s.driver;
    const Vector3 pos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
        tgt, MakeVec(0.0f, 0.0f, 2.2f));
    GRAPHICS::DRAW_MARKER(kStopMarkerType, pos, MakeVec(0.0f, 0.0f, 0.0f),
                          MakeVec(180.0f, 0.0f, 0.0f),
                          MakeVec(0.22f, 0.22f, 0.22f), 255, 255, 255, 90,
                          false, true, kStopMarkerRotOrder, false, nullptr,
                          nullptr, false);
}

// ----- Custom Pullover layer (section 12) -------------------------------------
// The addon layer on the proven core, per StarkillerVv's
// sequencing rule: it rides the same stop (same supervision
// family, same StopEnd funnel; the stop touches no lighting —
// §14) and never rewrites a core path. Its recipes are the ORIGINAL
// LSPDNX's own in-source Custom Pullover implementation
// (traffic.sc: LSPDNX_CP_FOLLOW_TOGGLE / LSPDNX_CP_MIMIC_TOGGLE /
// LSPDNX_CP_TICK / LSPDNX_CP_SET_LOCATION), reconciled with the
// main brief where the two speak: the original's numbers win
// where they exist. Three destination modes, mutually exclusive:
// Follow (the target follows the officer, then parks behind him
// when he stops — the computed endpoint), Mimic (the target
// holds the formation offset it had when Mimic engaged and
// crawls with the officer's movement in the stopped phase —
// the 2026-10-19 retune), Marker (the
// target parks at a player-placed ground marker). Plus the
// hold-horn reposition and the persisted Behaviour knobs.

bool StopHornDown() {
    return PAD::IS_CONTROL_PRESSED(0, kCtrlHorn) ||
           PAD::IS_CONTROL_PRESSED(2, kCtrlHorn) ||
           PAD::IS_DISABLED_CONTROL_PRESSED(0, kCtrlHorn) ||
           PAD::IS_DISABLED_CONTROL_PRESSED(2, kCtrlHorn);
}

// The original's mode-off settle: clear the driver's tasks, hold
// him with a TEMPACT_WAIT, pin the wheels — then the core's
// stopped hold owns the car from the next tick.
void StopCpSettle() {
    Pullover& s = g_stop;
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(s.driver);
    if (g_sn.tempAct)
        TASK::TASK_VEHICLE_TEMP_ACTION(s.driver, s.veh, kTempActWait,
                                       10000);
    if (g_sn.fwdSpeed) VEHICLE::SET_VEHICLE_FORWARD_SPEED(s.veh, 0.0f);
    s.holdAt = MISC::GET_GAME_TIMER();
}

// One follow task issue against the officer's CURRENT position:
// in a vehicle, TASK_VEHICLE_FOLLOW on that vehicle with the
// Behaviour style/distance (the original's call: 18.0,
// DRIVINGMODE_AVOIDCARS, 12 at the defaults); on foot, the
// original's fallback — drive to 6 m behind the officer ped.
void StopCpIssueFollow(Ped ped) {
    Pullover& s = g_stop;
    Vehicle ov = OfficerVehicle(ped);
    if (ov && g_sn.followTask) {
        float spd = 0.0f;
        int32_t mode = 0;
        CpFollowStyleParams(spd, mode);
        TASK::TASK_VEHICLE_FOLLOW(s.driver, s.veh, ov, spd, mode,
                                  CpFollowDistValue());
    } else if (g_sn.driveToCoord && g_sn.offset) {
        const Vector3 pt = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
            ped, MakeVec(0.0f, -6.0f, 0.0f));
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(
            s.driver, s.veh, pt, 8.0f, 0,
            uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh)), kFollowFootFlags,
            2.0f, 4.0f);
    }
}

void StopCpClearMarker(bool logIt) {
    Pullover& s = g_stop;
    StopRemoveBlip(s.markBlip);
    if (logIt) StopLogCp("cp=marker clear");
}

void StopCpSetFollow(bool on) {
    Pullover& s = g_stop;
    if (on) {
        if (!g_sn.followTask && !g_sn.driveToCoord)
            return; // no follow machinery registered: refuse
        // A driving mode supersedes an Order Out (section 18):
        // the driver gets back in to drive, so the order-out
        // state ends here — invariant: orderedOut implies no
        // driving CP mode is on.
        s.orderedOut = false;
        if (s.cpMode == kCpModeMarker) StopCpClearMarker(true);
        s.cpMode = kCpModeFollow;
        s.followState = 0;
        s.offStillChecks = 0;
        s.cpAt = 0; // first supervision issue is immediate
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(s.driver);
        Ped ped = 0;
        if (PlayerReady(ped)) StopCpIssueFollow(ped);
        Notify("Suspect following you");
        StopLogCp("cp=follow");
    } else {
        if (s.cpMode != kCpModeFollow) return;
        s.cpMode = kCpModeNone;
        s.followState = 0;
        s.offStillChecks = 0;
        // Stopped: the original's settle, where he sits. Still
        // travelling: park via the plain core delegation.
        if (s.phase == 2) StopCpSettle();
        else StopEnterParking(kParkCore);
        Notify("Follow off");
        StopLogCp("cp=off why=toggle");
    }
}

void StopCpSetMimic(bool on) {
    Pullover& s = g_stop;
    if (on) {
        if (!g_sn.driveToCoord) return;
        // A driving mode supersedes an Order Out (section 18),
        // as with Follow above.
        s.orderedOut = false;
        if (s.cpMode == kCpModeMarker) StopCpClearMarker(true);
        // Mimic drives only from Stopped (the original's phase
        // gate). If follow was DRIVING in the pulling-over phase,
        // restore the core delegation so the stop still completes
        // normally; the mimic mode then takes effect at Stopped.
        if (s.cpMode == kCpModeFollow && s.followState == 0 &&
            s.phase == 1)
            StopEnterParking(kParkCore);
        s.cpMode = kCpModeMimic;
        s.followState = 0;
        s.offStillChecks = 0;
        s.cpAt = 0; // first mimic issue is immediate (section 13)
        s.mimicForm = false; // formation captures fresh at the
                             // first Stopped cycle (2026-10-19
                             // retune: offset in the officer
                             // vehicle's frame, held all engagement)
        Notify("Suspect mimicking your position");
        StopLogCp("cp=mimic");
    } else {
        if (s.cpMode != kCpModeMimic) return;
        s.cpMode = kCpModeNone;
        s.mimicForm = false;
        if (s.phase == 2) StopCpSettle();
        Notify("Mimic off");
        StopLogCp("cp=off why=toggle");
    }
}

// Marker placement: A on the Mark Position row closes the menu
// and opens placement, seeded at the standing marker when one is
// being re-positioned, else in front of the suspect vehicle.
void StopPlaceBegin() {
    Pullover& s = g_stop;
    if (s.phase == 0 || !s.veh || !ENTITY::DOES_ENTITY_EXIST(s.veh))
        return;
    if (s.cpMode == kCpModeMarker) {
        g_place.x = s.markX;
        g_place.y = s.markY;
        g_place.z = s.markZ;
    } else {
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
        const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(s.veh);
        g_place.x = vp.x + fw.x * kPlaceSeedAhead;
        g_place.y = vp.y + fw.y * kPlaceSeedAhead;
        g_place.z = vp.z;
    }
    if (g_sn.groundZ) {
        float gz = 0.0f;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                MakeVec(g_place.x, g_place.y, g_place.z + 5.0f), &gz,
                false, false))
            g_place.z = gz;
    }
    g_place.active = true;
    g_place.armA = false;
    g_place.armB = false;
    g_place.lastMs = MISC::GET_GAME_TIMER();
    g_menu.open = false; // placement replaces the menu (his flow)
}

// Confirm: the marker locks at the cursor, the previous mode (if
// any) is superseded, and the driver is sent there through the
// shared release-and-repark machinery with the hint = the marker
// and the park heading = the suspect's heading at confirm time
// (he pulls forward into the spot).
void StopPlaceConfirm() {
    Pullover& s = g_stop;
    g_place.active = false;
    StopCpClearMarker(false); // a re-mark replaces the old blip
    s.cpMode = kCpModeMarker;
    s.followState = 0;
    s.offStillChecks = 0;
    s.markX = g_place.x;
    s.markY = g_place.y;
    s.markZ = g_place.z;
    s.markHeading = ENTITY::GET_ENTITY_HEADING(s.veh);
    if (g_sn.blipCoord) {
        s.markBlip = HUD::ADD_BLIP_FOR_COORD(
            MakeVec(s.markX, s.markY, s.markZ));
        if (s.markBlip && g_sn.blipColour)
            HUD::SET_BLIP_COLOUR(s.markBlip, kMarkerBlipColour);
        // A re-mark's fresh blip may recycle the handle the
        // just-cleared marker was parked under (its removal
        // above goes through the verified remover): the new
        // blip must not inherit the condemnation.
        if (s.markBlip) BlipGraveyardForget(s.markBlip);
    }
    Notify("Position marked");
    StopLogCp("cp=marker set");
    StopEnterParking(kParkMarker);
}

// Placement capture: while placing, the inputs the left stick and
// the A/B buttons would otherwise trigger must not reach the game
// (the officer's car must not drive off while he is placing).
// Every id is the dev_ng CONTROL_ACTION ordinal cross-checked
// against this build's hardware-proven constants — the stick axes
// in both control contexts, plus the A/B buttons' own ids and
// their sprint / handbrake / cinematic-camera aliases, plus the
// bumpers' full alias blocks (the G-13 second round below). The
// right stick and camera stay free. Reads use the disabled-aware
// path, like the menu's.
void StopPlaceCapture() {
    static constexpr int32_t kPlaceCaptureIds[] = {
        30,          // INPUT_MOVE_LR
        31,          // INPUT_MOVE_UD
        32,          // INPUT_MOVE_UP_ONLY
        33,          // INPUT_MOVE_DOWN_ONLY
        34,          // INPUT_MOVE_LEFT_ONLY
        35,          // INPUT_MOVE_RIGHT_ONLY
        59,          // INPUT_VEH_MOVE_LR (dev_ng's ordinal for
                     // this game — the header's own order, not
                     // the PC community listing's 7/8)
        60,          // INPUT_VEH_MOVE_UD
        kCtrlAccept, // 201 INPUT_FRONTEND_ACCEPT (A itself)
        kCtrlCancel, // 202 INPUT_FRONTEND_CANCEL (B itself)
        kCtrlSprint, // 21 (A on foot)
        kCtrlVehHandbrake, // 76 (A in a vehicle)
        kCtrlVehCinCam,    // 80 (B in a vehicle)
        // The bumpers' full alias blocks, mirroring
        // MenuCaptureInput's hardware-proven resolution (G-13,
        // second round, 2026-10-20): the wheel fix disabled
        // RB's frontend id and the wheel family, and RB still
        // reached the game while placing — its on-foot action
        // INPUT_COVER (44) was in NEITHER placement set, and
        // this capture never carried the frontend ids at all.
        // LB shares the hole (its tap is THROW_GRENADE, 58).
        // Placement reads no bumper id here (A/B + stick axes
        // only), so the whole set is pure suppression.
        kCtrlLb,     // 205 INPUT_FRONTEND_LB
        kCtrlRb,     // 206 INPUT_FRONTEND_RB
        kCtrlCover,  //  44 (RB on foot)
        kCtrlVehAttack,      //  69 (RB, drive-by fire)
        kCtrlVehFlyYawRight, //  90 (RB)
        kCtrlParachuteBrakeRight, // 153 (RB)
        kCtrlThrowGrenade,   //  58 (LB tap)
        kCtrlVehAim,         //  68 (LB, drive-by aim)
        kCtrlVehFlyYawLeft,  //  89 (LB)
        kCtrlParachuteBrakeLeft,  // 152 (LB)
        // D-pad Left/Right + the headlight id (AUDIT-I F2,
        // 2026-10-20): placement is reachable seated — "exactly
        // the normal case" (StopPlaceTick) — where D-pad Left is
        // the DLS stage/mute press and D-pad Right is the
        // headlight press. Both classifiers now stand down on
        // g_place.active / g_tm.placing in their own gates (the
        // load-bearing half: both sample disabled-aware, so no
        // capture could stand them down); these disables are
        // the game-facing half — with the headlight handler
        // stood down, its every-frame disable of 74 lapses, and
        // this capture is what keeps the press (and the vanilla
        // headlight cycle behind it) from reaching the game
        // while the editor holds the pad. Placement reads none
        // of the three ids (A/B + stick axes only), and its
        // reads ride the disabled-aware path regardless.
        kCtrlLeft,         // 189 INPUT_FRONTEND_LEFT
        kCtrlRight,        // 190 INPUT_FRONTEND_RIGHT
        kCtrlVehHeadlight, //  74 INPUT_VEH_HEADLIGHT
    };
    for (int32_t id : kPlaceCaptureIds) {
        PAD::DISABLE_CONTROL_ACTION(0, id, true);
        PAD::DISABLE_CONTROL_ACTION(2, id, true);
    }
    CaptureReplayControls();
    CaptureWeaponWheelControls();
}

// The destination presentation (section 13): a translucent red
// cylinder pillar — the classic checkpoint look — standing on
// the flat ring, so the spot reads from down the street and at
// the curb alike. One function serves the placement cursor and
// the standing marker. The pillar bobs on the cursor only, via
// the marker's own bobUpAndDown flag (no per-frame animation
// machinery); the ring never bobs, so the pair stays planted at
// its base either way.
void StopDrawGroundMarker(float x, float y, float z, bool cursor) {
    GRAPHICS::DRAW_MARKER(kMarkerPillarType, MakeVec(x, y, z),
                          MakeVec(0.0f, 0.0f, 0.0f),
                          MakeVec(0.0f, 0.0f, 0.0f),
                          MakeVec(2.6f, 2.6f, 6.0f), 255, 30, 30, 110,
                          cursor, false, kStopMarkerRotOrder, false,
                          nullptr, nullptr, false);
    GRAPHICS::DRAW_MARKER(kMarkerRingType, MakeVec(x, y, z + 0.05f),
                          MakeVec(0.0f, 0.0f, 0.0f),
                          MakeVec(0.0f, 0.0f, 0.0f),
                          MakeVec(3.0f, 3.0f, 1.0f), 255, 30, 30, 170,
                          false, false, kStopMarkerRotOrder, false,
                          nullptr, nullptr, false);
}

// One placement stick axis, read on both of its control ids in
// both groups, largest magnitude wins (section 13): the left
// stick reports as INPUT_MOVE_* (30/31) on foot and as
// INPUT_VEH_MOVE_* (59/60) in a vehicle — dev_ng's
// CONTROL_ACTION enum ordinals, verified against the header
// itself. Merging the pairs makes the slide live in whichever
// context the officer is in when he places the marker.
float StopPlaceAxis(int32_t idA, int32_t idB) {
    float best = 0.0f;
    const int32_t ids[2] = {idA, idB};
    for (int32_t g = 0; g <= 2; g += 2) {
        for (int32_t i = 0; i < 2; ++i) {
            const float v = PAD::GET_DISABLED_CONTROL_NORMAL(g, ids[i]);
            const float av = v < 0.0f ? -v : v;
            const float ab = best < 0.0f ? -best : best;
            if (av > ab) best = v;
        }
    }
    return best;
}

void StopPlaceTick(Ped ped, bool ready, int32_t now) {
    (void)ped; // placement reads the suspect, not the officer ped
    if (!g_place.active) return;
    Pullover& s = g_stop;
    // Abort home: the stop ended under placement (StopEnd also
    // clears the flag), the menu came back, or the player is gone.
    // Silent — a cursor leaves no trace; a confirmed marker stands.
    if (s.phase == 0 || g_menu.open || !ready) {
        g_place.active = false;
        return;
    }
    StopPlaceCapture();
    if (!CtrlDown(kCtrlAccept)) g_place.armA = true;
    if (!CtrlDown(kCtrlCancel)) g_place.armB = true;
    if (g_place.armB && CtrlJust(kCtrlCancel)) {
        // B: back into the menu on the Pullover page; the cursor
        // position is discarded.
        g_place.active = false;
        g_menu.open = true;
        g_menu.page = 3;
        MenuCaptureInput();
        return;
    }
    if (g_place.armA && CtrlJust(kCtrlAccept)) {
        StopPlaceConfirm();
        return;
    }
    // Left stick slide, camera-relative over the ground plane.
    // dev_ng's pad header documents the axis convention in the
    // enum itself: MOVE_LR / MOVE_UD return -1 (left/up) .. +1
    // (right/down) — so stick up is negative UD, and "away from
    // the camera" is -UD along the camera's ground forward. The
    // stick is read on BOTH axis pairs (StopPlaceAxis): on foot
    // it reports on MOVE (30/31); in a vehicle the same stick
    // drives VEH_MOVE (59/60) — reading only 30/31 risked a dead
    // slide in exactly the normal case, the officer seated in
    // his car (section 13 audit).
    const float lr = StopPlaceAxis(30, 59);
    const float ud = StopPlaceAxis(31, 60);
    int32_t dt = now - g_place.lastMs;
    g_place.lastMs = now;
    if (dt < 0) dt = 0;
    if (dt > 100) dt = 100;
    const float kDead = 0.12f;
    const bool moveX = lr > kDead || lr < -kDead;
    const bool moveY = ud > kDead || ud < -kDead;
    if ((moveX || moveY) && dt > 0) {
        const Vector3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
        const float yaw = rot.z * 0.017453292f;
        const float fx = -DoorSin(yaw), fy = DoorCos(yaw); // ground fwd
        const float rx = fy, ry = -fx;                     // right
        const float step = kPlaceSpeed * (float(dt) * 0.001f);
        if (moveX) {
            g_place.x += rx * lr * step;
            g_place.y += ry * lr * step;
        }
        if (moveY) {
            const float f = -ud;
            g_place.x += fx * f * step;
            g_place.y += fy * f * step;
        }
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
        float dx = g_place.x - vp.x, dy = g_place.y - vp.y;
        const float d2 = dx * dx + dy * dy;
        if (d2 > kPlaceRadius * kPlaceRadius) {
            const float d = DoorSqrt(d2);
            dx = dx / d * kPlaceRadius;
            dy = dy / d * kPlaceRadius;
            g_place.x = vp.x + dx;
            g_place.y = vp.y + dy;
        }
    }
    if (g_sn.groundZ) {
        float gz = 0.0f;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                MakeVec(g_place.x, g_place.y, g_place.z + 5.0f), &gz,
                false, false))
            g_place.z = gz;
    }
    if (g_sn.drawMarker)
        StopDrawGroundMarker(g_place.x, g_place.y, g_place.z, true);
}

// The layer's per-tick work, called from PulloverTick inside the
// active stop, after the core's own cancel machinery: placement,
// the standing marker's render, mimic's cadence drive, the
// hold-horn reposition, and follow's 500 ms supervision. Nothing
// here ends a stop — every end still funnels through StopEnd.
void StopCpTick(Ped ped, bool ready, int32_t now) {
    Pullover& s = g_stop;
    StopPlaceTick(ped, ready, now);
    if (s.phase == 0) return;
    // The standing marker renders in red while the car is
    // travelling to it (section 22): arrival retires the
    // pillar/ring — the destination is reached. The point
    // itself stands (the hold-horn re-park still targets it,
    // and re-entering the parking phase brings the visual
    // back for that drive); the map blip is the stop's own
    // bookkeeping and keeps its existing lifecycle.
    if (s.cpMode == kCpModeMarker && s.phase == 1 &&
        g_sn.drawMarker && ready) {
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
        if (StopDist2D(pp, MakeVec(s.markX, s.markY, s.markZ)) < 200.0f)
            StopDrawGroundMarker(s.markX, s.markY, s.markZ, false);
    }
    // Mimic (retuned 2026-10-19, superseding section 13's
    // beside-point seek): the target MIRRORS the officer's
    // movement in formation — "should crawl forward and mimic
    // my movement". The re-issue discipline is section 13's:
    // the drive task is re-issued on the CP supervision cadence
    // (500 ms, sharing s.cpAt with follow), NOT per tick — the
    // first build re-issued every frame and the driver could
    // never actually roll. What changed is the point, the
    // speed, and when an issue happens at all:
    //   Point — at the engagement's first Stopped cycle the
    //     target's offset in the officer vehicle's frame is
    //     captured once (s.mimicOffX/Y, the beside point's own
    //     frame convention: right = (fw.y, -fw.x)); every cycle
    //     re-applies that offset to the vehicle's CURRENT pose,
    //     so the point displaces exactly as he displaces and
    //     the captured gap is the gap it holds — the point is
    //     never his position, so it cannot close on his bumper.
    //     Section 13 sought a beside point (±4.0, -2.0) instead:
    //     from a normal stop the car had to fall back alongside
    //     him before it could "mirror" anything.
    //   Side — the Mimic Side row is wired again (2026-11-13,
    //     option B, StarkillerVv's pick: flip live). The point's
    //     lateral component is the captured offset negated
    //     while the row reads Left: section 12's discipline —
    //     the sign of the offset's X, read every cycle — laid
    //     over the retune's captured formation. The capture
    //     itself is never mutated (the capture-once model
    //     stands); a mid-stop row change negates the LIVE
    //     formation's lateral offset on the next supervision
    //     cycle — the same cadence every mimic drive issue
    //     uses — with no re-capture, and the flip is logged
    //     (cp=mimic side=*). Neither PC original has a side
    //     knob to copy timing from (Custom Pullover's
    //     TrafficStopAssist.MimicMe and Traffic Policer's
    //     mimicMe both re-derive their drive point from the
    //     player car's live pose every ~60 ms; LSPDFR itself
    //     has no mimic) — live application is the PC shape:
    //     nothing on the PC side is frozen at capture either.
    //   Speed — his own, capped at kMimicCreepSpeed, with NO
    //     floor: section 13 substituted the full cap whenever
    //     he was (nearly) still, so the car charged the beside
    //     spot at 2.5 m/s while he sat parked.
    //   Issue — only while he is actually moving
    //     (>= kMimicMoveThreshold) and the car sits outside
    //     kMimicArriveDist of the point. He stops: nothing new
    //     is issued, and the outstanding task brakes into its
    //     2.0 stop range at the last point — the car stops
    //     where his movement stopped. Inside the arrive radius
    //     no task is re-issued, so it never orbits the point.
    // The heading settle survives, tightened: at the point,
    // nearly stopped, AND the officer also still, one
    // SET_ENTITY_HEADING aligns the car with the vehicle.
    // The anchor is the officer VEHICLE only: on foot the block
    // is inert — the officer's walk to the window is not a
    // movement a stopped car should crawl after (section 13's
    // ped-anchor fallback could set it rolling beside him).
    if (s.cpMode == kCpModeMimic && s.phase == 2 && ready &&
        g_sn.driveToCoord && now - s.cpAt >= kStopSuperviseMs) {
        s.cpAt = now;
        Vehicle av = OfficerVehicle(ped);
        if (av) {
            const Vector3 ap = ENTITY::GET_ENTITY_COORDS(av, false);
            const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(av);
            if (!s.mimicForm) {
                const Vector3 vp0 =
                    ENTITY::GET_ENTITY_COORDS(s.veh, false);
                const float rx = vp0.x - ap.x;
                const float ry = vp0.y - ap.y;
                s.mimicOffX = rx * fw.y - ry * fw.x;
                s.mimicOffY = rx * fw.x + ry * fw.y;
                s.mimicForm = true;
                s.mimicSideLeft = CpMimicLeft();
                StopLogCp("cp=mimic form");
            }
            // Mimic Side, read every cycle (section 12's
            // discipline): a selection change against the
            // standing capture flips the formation's side on
            // THIS cycle and is logged. The applied lateral
            // offset is the captured offset negated while the
            // row reads Left; the capture itself never moves.
            const bool sideLeft = CpMimicLeft();
            if (s.mimicSideLeft != sideLeft) {
                s.mimicSideLeft = sideLeft;
                StopLogCp(sideLeft ? "cp=mimic side=left"
                                   : "cp=mimic side=right");
            }
            const float offX =
                (s.mimicOffX < 0.0f ? -s.mimicOffX : s.mimicOffX) *
                (sideLeft ? -1.0f : 1.0f);
            Vector3 pt;
            if (g_sn.offset) {
                pt = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                    av, MakeVec(offX, s.mimicOffY, 0.0f));
            } else {
                pt = MakeVec(
                    ap.x + fw.y * offX + fw.x * s.mimicOffY,
                    ap.y - fw.x * offX + fw.y * s.mimicOffY,
                    ap.z);
            }
            const Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
            const float dPt = StopDist2D(vp, pt);
            const float oSpd = ENTITY::GET_ENTITY_SPEED(av);
            const bool arrived =
                dPt <= kMimicArriveDist &&
                ENTITY::GET_ENTITY_SPEED(s.veh) < 0.5f;
            if (arrived) {
                if (oSpd < kMimicMoveThreshold && g_sn.setHeading)
                    ENTITY::SET_ENTITY_HEADING(
                        s.veh, ENTITY::GET_ENTITY_HEADING(av));
            } else if (oSpd >= kMimicMoveThreshold &&
                       dPt > kMimicArriveDist) {
                const float spd =
                    oSpd > kMimicCreepSpeed ? kMimicCreepSpeed : oSpd;
                TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                    s.driver, s.veh, pt, spd, 0,
                    uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh)),
                    kFollowMimicFlags, 2.0f, 4.0f);
            }
        }
    }
    // Hold-horn reposition (the original's stage 3/4 horn hold,
    // on its SET_LOCATION recipe): Stopped phase, officer seated
    // in the officer vehicle, no driving mode owning the car's
    // position, menu closed, not placing. Fires ONCE per hold at
    // 800 ms; a tap does nothing. With a marker standing, the
    // driver re-parks AT the marker; otherwise the Behaviour
    // Reposition knob picks the destination.
    if (s.phase == 2 &&
        (s.cpMode == kCpModeNone || s.cpMode == kCpModeMarker) &&
        !g_menu.open && !g_place.active && ready && g_p2n.vehIn &&
        g_p2n.seatPed) {
        const Vehicle cur = PED::GET_VEHICLE_PED_IS_IN(ped, false);
        const bool seated =
            cur == s.officerVeh &&
            VEHICLE::GET_PED_IN_VEHICLE_SEAT(cur, -1, false) == ped;
        if (seated && StopHornDown()) {
            if (s.hornHoldAt == 0) {
                s.hornHoldAt = now;
            } else if (!s.hornFired &&
                       now - s.hornHoldAt >= kCpHornHoldMs) {
                s.hornFired = true;
                if (s.cpMode == kCpModeMarker) {
                    StopEnterParking(kParkMarker);
                    StopLogCp("cp=reposition via=horn dest=marker");
                } else if (CpReposBehind()) {
                    StopEnterParking(kParkBehind);
                    StopLogCp("cp=reposition via=horn dest=behindme");
                } else {
                    StopEnterParking(kParkCore);
                    StopLogCp("cp=reposition via=horn dest=newspot");
                }
                Notify("Relocating the stop");
            }
        } else {
            s.hornHoldAt = 0;
            s.hornFired = false;
        }
    } else {
        s.hornHoldAt = 0;
        s.hornFired = false;
    }
    // Follow supervision, on the stop's 500 ms cadence.
    if (s.cpMode != kCpModeFollow) return;
    if (now - s.cpAt < kStopSuperviseMs) return;
    s.cpAt = now;
    if (!ready) return;
    Vehicle ov = OfficerVehicle(ped);
    if (s.followState == 0) {
        // Driving: (re)issue the follow. dev_ng's SCRIPT_TASK_NAME
        // enum has no enumerator for the follow task to poll, so
        // loss recovery is this cadence re-issue — the original
        // re-issued per frame; 500 ms rides the stop's existing
        // supervision, as briefed.
        StopCpIssueFollow(ped);
        // Officer-still sampling (same arrival discipline family
        // as the core): two consecutive still samples with the
        // officer in a vehicle end the follow at the computed
        // endpoint behind him.
        if (ov) {
            if (ENTITY::GET_ENTITY_SPEED(ov) < 0.5f) {
                if (++s.offStillChecks >= 2) {
                    s.offStillChecks = 0;
                    s.followState = 1;
                    StopEnterParking(kParkBehind);
                    StopLogCp("cp=follow parked");
                }
            } else {
                s.offStillChecks = 0;
            }
        } else {
            s.offStillChecks = 0;
        }
    } else {
        // Endpoint parking (1) or parked at the endpoint (2): if
        // the officer pulls away again, return to follow — the
        // guidance loop.
        if (ov && ENTITY::GET_ENTITY_SPEED(ov) >= 1.0f) {
            s.followState = 0;
            s.offStillChecks = 0;
            if (s.phase == 2) s.phase = 1; // the hold releases; the
                // follow branch owns the car from here
            if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(s.driver);
            StopCpIssueFollow(ped);
        }
    }
}

// ----- Walk-up interaction (section 17) ---------------------------------------
// The stopped stop's second half (StarkillerVv, 2026-10-18:
// "Walkup to driver, press dpad right to open trafic stop menu
// and all that goes with it"), realizing the walk-up design
// agreed 2026-10-08 — proximity, prompt, context menu — with HIS
// binding: D-pad Right opens the menu. (The 2026-10-08 design
// used Y; his spec here supersedes it.) While the officer stands
// at the driver's window, a help-text prompt shows, D-pad Right
// opens the LSPDNX menu directly on the Pullover page, and the
// page carries the driver-interaction block: the persona readout
// (§16's record — the same one this stop counted), Request ID,
// and Ticket. Nothing here moves the stop: the stopped hold
// already owns the driver, the walk-up only reads state and
// writes persona bookkeeping. The §14 doctrine is untouched —
// D-pad Right here is a UI input read, never a light write, and
// the headlight handler that owns the same pad direction while
// driving is inert on foot by its own gate.
//
// The context: a stop in the stopped hold (phase 2), the
// officer ON FOOT, within kWalkupRange of the DRIVER ped. It is
// the one gate shared by the prompt, the menu open, and the two
// actions, so what the prompt offers is exactly what the press
// delivers and what the rows will accept.

// The stop's linked persona record, or null when the stop is
// unlinked (the pool was full at StopBegin) — re-validated
// against the driver handle, the StopCountStopped rule.
PersonaRec* StopDriverPersona() {
    Pullover& s = g_stop;
    if (s.personaSlot < 0 || s.personaSlot >= 16) return nullptr;
    PersonaRec& p = g_core.personas[s.personaSlot];
    if (!p.used || p.ped != s.driver) return nullptr;
    return &p;
}
// ELicenseState spelled out (api.h PF_LICENSE): 0 None,
// 1 Unlicensed, 2 Expired, 3 Valid, 4 Suspended.
const char* LicenseStateName(int32_t license) {
    switch (license) {
        case 1: return "Unlicensed";
        case 2: return "Expired";
        case 3: return "Valid";
        case 4: return "Suspended";
        case 5: return "Revoked"; // written by Records & Court only
        default: return "None";
    }
}
void StopDriverName(const PersonaRec& p, StrBuf& out) {
    int32_t fi = p.firstIdx, li = p.lastIdx;
    if (fi < 0) fi = 0;
    if (fi > 99) fi = 99;
    if (li < 0) li = 0;
    if (li > 99) li = 99;
    out.Add(p.gender == 1 ? kFirstFemale[fi] : kFirstMale[fi]);
    out.Add(" ");
    out.Add(kLastNames[li]);
}
// ----- Stop The Ped (section 18) ----------------------------------------------
// The second addon layer on the stop (StarkillerVv's pick,
// 2026-10-18: the Stop The Ped kit), and the second half of his
// two-context picture for D-pad Right:
//
//   driver IN the car, officer at the window -> the walk-up
//     context (section 17): D-pad Right opens the Traffic
//     Stop menu, with its interaction block (section 25 — the
//     block lived on the Pullover page, then its Driver
//     subpage, before becoming its own menu; the 2026-10-19
//     opener swap (section 25.4) moved it to LB + D-pad Left
//     for a day, and section 28 moved it back the same day —
//     the chord now opens the Pullover page instead).
//   driver OUT of the car, officer at the ped -> the ped
//     context (this section): D-pad Right opens the Stop The
//     Ped page, with questions, tests and searches.
//
// The bridge between them is Order Out, a new row in the
// walk-up block: the driver leaves the car and stands, and from
// that moment the stopped hold runs in its ped form and the
// interaction moves to this page. The contexts are mutually
// exclusive by the driver's seat state — the walk-up context
// refuses while orderedOut, the ped context requires it — so
// one press always has exactly one meaning. Everything here is
// flavor and record: a positive test or a contraband find
// journals and logs its outcome for Records, and changes
// nothing else in v1 — no wanted level, no pursuit effect
// (both belong to their own phases), and Detain/Arrest rows do
// not exist here at all: Custody owns them.

// The driver is out: the order was given at this stop AND he is
// physically out of the stop vehicle. The order alone is not
// enough — during the exit the leave task still owns him, and
// the ped interaction starts when he is standing. The physical
// test is the same primitive as the officer's on-foot test
// (section 21.8): GET_VEHICLE_PED_IS_IN names his last vehicle,
// not his current state, so this leg reads IS_PED_IN_ANY_VEHICLE
// too — the ped context can only pass if BOTH legs read reality.
bool StopDriverOut() {
    if (g_contact.active) return ContactDriverOut();
    Pullover& s = g_stop;
    if (!s.orderedOut || !s.driver ||
        !ENTITY::DOES_ENTITY_EXIST(s.driver))
        return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    return !PED::IS_PED_IN_ANY_VEHICLE(s.driver, false);
}
// The ped menu's availability (its pages' membership and its
// lapse rule): the stop is Stopped and its driver has been
// ordered out. The order is the state truth — the menu is
// available the moment it is given (his exit takes a second);
// the ACTIONS below gate on the stricter ped context, which
// also requires him standing.
bool StopPedPageAvailable() {
    return (g_stop.phase == 2 && g_stop.orderedOut) || ContactPedLive();
}
// The ped context: the one gate shared by the ped prompt, the
// menu open, and the ped actions — stop Stopped, driver out,
// officer on foot within kPedRange of the driver ped. It
// mirrors StopWalkupContext exactly, on the other seat state.
bool StopPedContext(Ped ped, bool ready) {
    if (g_contact.active) return ContactPedContext(ped, ready);
    Pullover& s = g_stop;
    if (s.phase != 2 || !ready) return false;
    if (!StopDriverOut()) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(s.driver, false);
    return StopDist2D(pp, dp) <= kPedRange;
}
// The context for readers outside the stop (DoorLock's yield):
// the same computation against the live player.
bool StopPedHolds() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    return StopPedContext(ped, ready);
}

// Order Out (walk-up block, Pullover page): the driver leaves
// the car and waits. The original's own recipe — its
// LSPDNX_TRAFFIC_ORDER_OUT is TASK_LEAVE_VEHICLE with default
// flags and nothing else; the standing is supplied by the
// hold's ped form in PulloverTick (TASK_STAND_STILL refreshed
// on the hold cadence once he is out). Gated on the walk-up
// context like its block neighbours: he is ordered out from
// the window. Ordering out re-rolls nothing (section 15's roll
// belongs to arrivals) and ends nothing; the stop continues
// with the driver on foot, and End Stop releases him there —
// StopEnd clears his tasks and releases both entities exactly
// as for a seated driver. There is no Order In in v1.
void StopOrderOut() {
    Pullover& s = g_stop;
    if (!g_sn.leaveVeh) return; // the row reads "Unavailable"
    if (SubOrderedOut()) {
        Notify("Driver already out");
        return;
    }
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (!StopWalkupGate(ped, ready)) {
        Notify("Order out - step to the driver's window");
        return;
    }
    // He must actually be seated to be ordered out (the re-seat
    // guard keeps him so; a transient empty seat is a no-op).
    if (!g_p2n.seatPed ||
        VEHICLE::GET_PED_IN_VEHICLE_SEAT(SubjectVeh(), -1, false) !=
            SubjectPed())
        return;
    // The driving CP modes own the car's movement, which an
    // on-foot driver ends: Follow and Mimic turn off (the
    // invariant the hold relies on — orderedOut implies no
    // driving mode). A standing marker owns no task and stays.
    // (A contact has no CP modes; the block is the stop's.)
    if (!g_contact.active &&
        (s.cpMode == kCpModeFollow || s.cpMode == kCpModeMimic)) {
        s.cpMode = kCpModeNone;
        s.followState = 0;
        s.mimicForm = false;
    }
    SubOrderedOut() = true;
    TASK::TASK_LEAVE_VEHICLE(SubjectPed(), SubjectVeh(), 0);
    Notify("Driver ordered out");
    StopLogCp(g_contact.active ? "contact orderout" : "orderout");
}

// The per-stop impairment truth, rolled ONCE — lazily, at the
// first question or test that needs it — so the drinking
// answer, the breathalyzer and the swab can never disagree
// with each other or with a repeat press. Weights (a v1
// choice, documented as such): alcohol 70% sober / 15% under
// the limit (0.03–0.07) / 15% over (0.08–0.15); drugs an
// independent 20% positive. Fails sober: without the RNG probe
// the driver reads clean on every test.
void StopRollImpairment() {
    if (SubImpairRolled()) return;
    SubImpairRolled() = true;
    SubImpairBac() = 0;
    SubImpairDrugs() = false;
    if (!g_sn.randomInt) return;
    const int32_t a = MISC::GET_RANDOM_INT_IN_RANGE(0, 100);
    if (a >= 85)
        SubImpairBac() = 8 + MISC::GET_RANDOM_INT_IN_RANGE(0, 8);
    else if (a >= 70)
        SubImpairBac() = 3 + MISC::GET_RANDOM_INT_IN_RANGE(0, 5);
    SubImpairDrugs() = MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < 20;
}
// A BAC in hundredths as feed/row text: 0 -> "0.00", 7 ->
// "0.07", 11 -> "0.11".
void StopBacText(int32_t bac, StrBuf& out) {
    out.Add("0.");
    if (bac < 10) out.Add("0");
    out.Num(bac);
}
// The stop car's log identity, the StopTicket pattern.
uint32_t StopLogModel() {
    Pullover& s = g_stop;
    return s.veh && ENTITY::DOES_ENTITY_EXIST(s.veh)
               ? uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh))
               : 0;
}

// Ask Questions: three preset questions on a cycling row. The
// licence answer is the persona's truth, the drinking answer
// is the impairment truth, the destination is flavor — each
// press posts ONE feed line, the driver's answer, in the
// plugin's voice.
void StopAskQuestion() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (!StopPedContext(ped, ready)) {
        Notify("Questions - stand by the driver");
        return;
    }
    int32_t q = SubQuestionIdx();
    if (q < 0 || q > 2) q = 0;
    StrBuf msg;
    msg.Add("Driver: ");
    if (q == 0) {
        PersonaRec* p = SubjectPersona();
        if (!p || !p->ready)
            msg.Add("\"It's in my wallet, officer.\"");
        else if (p->license == 3)
            msg.Add("\"It's valid, officer.\"");
        else if (p->license == 4)
            msg.Add("\"It's suspended... I was about to sort "
                    "that out.\"");
        else if (p->license == 2)
            msg.Add("\"It expired last month - I'll renew it, "
                    "I swear.\"");
        else if (p->license == 1)
            msg.Add("\"I don't actually have one...\"");
        else
            msg.Add("\"I don't have any ID on me.\"");
    } else if (q == 1) {
        static constexpr const char* kDest[5] = {
            "\"Just heading home.\"", "\"On my way to work.\"",
            "\"Going to see a friend.\"",
            "\"Running a few errands.\"", "\"Headed to the shops.\""};
        int32_t pick = 0;
        if (g_sn.randomInt)
            pick = MISC::GET_RANDOM_INT_IN_RANGE(0, 5);
        msg.Add(kDest[pick]);
    } else {
        StopRollImpairment();
        if (SubImpairBac() >= 8)
            msg.Add("\"I only had a couple...\"");
        else if (SubImpairBac() > 0)
            msg.Add("\"Just one beer, earlier.\"");
        else
            msg.Add("\"No, officer. Nothing.\"");
    }
    Notify(msg.buf);
}
// Breathalyzer: reports the rolled BAC verbatim — repeat
// presses agree because the roll is per-stop state, never
// re-rolled. Journaled and logged on every executed test. ONE
// core for both interaction pages (the section 19 offence
// pattern: the caller passes its own context verdict and
// refusal line) — the ped form below and the window form on
// the Driver subpage (section 21 restored the tests at the
// window; the impairment state is stop-scoped, so the two
// forms can never disagree).
void StopBreathalyzerCore(bool contextOk, const char* refuseLine) {
    if (!contextOk) {
        Notify(refuseLine);
        return;
    }
    StopRollImpairment();
    SubBreathDone() = true;
    const int32_t code =
        SubImpairBac() == 0 ? 0 : SubImpairBac() < 8 ? 1 : 2;
    StrBuf msg;
    msg.Add("Breathalyzer: ");
    StopBacText(SubImpairBac(), msg);
    if (code == 2) msg.Add(" - over the limit");
    Notify(msg.buf);
    PushEvent(LxApi::EV_BREATHALYZER, int32_t(SubjectPed()), code);
    const uint32_t m = SubjectLogModel();
    StopLogBreathalyzer(m ? VehicleModelKey(m) : nullptr, m,
                        SubImpairBac(), code);
}
// The two forms: at the ped (Stop The Ped menu's Tests
// subpage) and at the window (the Driver subpage) — same core,
// own contexts.
void StopBreathalyzer() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopBreathalyzerCore(StopPedContext(ped, ready),
                         "Breathalyzer - stand by the driver");
}
void StopBreathalyzerWindow() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopBreathalyzerCore(StopWalkupGate(ped, ready),
                         "Breathalyzer - step to the driver's window");
}
// Drug swab: the rolled drug truth, same discipline — ONE core
// for both pages, like the breathalyzer.
void StopDrugSwabCore(bool contextOk, const char* refuseLine) {
    if (!contextOk) {
        Notify(refuseLine);
        return;
    }
    StopRollImpairment();
    SubSwabDone() = true;
    Notify(SubImpairDrugs() ? "Drug swab: positive"
                            : "Drug swab: negative");
    PushEvent(LxApi::EV_DRUG_SWAB, int32_t(SubjectPed()),
              SubImpairDrugs() ? 1 : 0);
    const uint32_t m = SubjectLogModel();
    StopLogDrugSwab(m ? VehicleModelKey(m) : nullptr, m,
                    SubImpairDrugs());
}
void StopDrugSwab() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopDrugSwabCore(StopPedContext(ped, ready),
                      "Drug swab - stand by the driver");
}
void StopDrugSwabWindow() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopDrugSwabCore(StopWalkupGate(ped, ready),
                      "Drug swab - step to the driver's window");
}
// Frisk: each press searches fresh (different pockets) UNTIL
// something is found — one find state per stop, so the record
// stays clean and a repeat press reports the same find. A
// find is flavor + journal/log only in v1: no mechanical
// consequence rides on it yet.
// Item pool: Lucianboi's StopThePed PatDownItems (63), adopted
// by Records & Court (COMPULITE.md): a find draws from the
// Red+Yellow tiers (kClPatDrawCount) — the tiers StopThePed
// semantics treat as a find; the draw probability is unchanged.
void StopFrisk() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (!StopPedContext(ped, ready)) {
        Notify("Frisk - stand by the driver");
        return;
    }
    // Illegal-carry discovery (2026-10-30, IDCARD-AUDIT
    // Item 2): inside the shipped roll/latch structure — the
    // one 25% roll, no second draw — a successful roll on an
    // unlicensed carrier finds his firearm (item 0) instead
    // of drawing. The marker flag is local to this press and
    // set on the truth branch ONLY, so the log's
    // firearm=unlicensed marker can never ride a random
    // item-0 draw. Knowledge only: nothing is filed, flagged
    // or written by the discovery.
    bool firearmFind = false;
    if (!SubFriskFound() && g_sn.randomInt) {
        const bool rollSucceeded =
            MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < 25;
        PersonaRec* p = SubjectPersona();
        const bool pReady = p && p->ready;
        if (FriskFirearmFind(pReady ? p->carries : 0,
                              pReady ? p->firearmLicensed : 0,
                              rollSucceeded)) {
            SubFriskFound() = true;
            SubFriskItem() = 0;
            firearmFind = true;
        } else if (rollSucceeded) {
            SubFriskFound() = true;
            SubFriskItem() =
                MISC::GET_RANDOM_INT_IN_RANGE(0, kClPatDrawCount);
        }
    }
    StrBuf msg;
    msg.Add("Frisk: ");
    msg.Add(SubFriskFound() ? "found " : "nothing found");
    if (SubFriskFound()) msg.Add(kClPatItems[SubFriskItem()].name);
    Notify(msg.buf);
    PushEvent(LxApi::EV_FRISK, int32_t(SubjectPed()),
              SubFriskFound() ? 1 : 0);
    const uint32_t m = SubjectLogModel();
    StopLogFrisk(m ? VehicleModelKey(m) : nullptr, m, SubFriskFound(),
                 SubFriskFound() ? kClPatItems[SubFriskItem()].name
                                 : nullptr,
                 firearmFind);
}
// The vehicle-search item pool. Section 18 put the search on
// this page as one whole-car roll behind its own near-car gate;
// section 20 superseded that entry point with a dedicated
// search menu (per-compartment searches) — the gate moved into
// section 20's StopSearchContext and the per-area searches draw
// their finds from this same pool: Lucianboi's StopThePed
// VehicleItems (98), Red+Yellow tiers (kClVehDrawCount).

// The driver readout rows, ONE implementation for both
// interaction pages (Pullover rows 10–14 and the ped page's
// rows 0–4 render identically): the stop's linked persona,
// held behind "Not requested" until Request ID is used at
// THIS stop — the reveal is stop-scoped, so it reads the
// same on whichever page the officer is standing at.
void StopReadoutRow(int32_t which, const char*& label, StrBuf& value) {
    PersonaRec* p = SubIdRequested() ? SubjectPersona() : nullptr;
    switch (which) {
        case 0:
            label = "Driver";
            if (p) StopDriverName(*p, value);
            else value.Add("Not requested");
            break;
        case 1:
            label = "License";
            value.Add(p ? LicenseStateName(p->license)
                        : "Not requested");
            break;
        case 2:
            label = "Wanted";
            value.Add(p ? (p->wanted ? "Yes" : "No")
                        : "Not requested");
            break;
        case 3:
            label = "Citations";
            if (p) value.Num(p->citations);
            else value.Add("Not requested");
            break;
        case 5:
            // The vehicle record (section 19): the per-stop
            // roll made at the Request ID reveal — behind the
            // same "Not requested" gate, since the record is
            // only learned with the ID. On a pure ped contact
            // there is no vehicle: the rows say so.
            label = "Insurance";
            value.Add(p ? ((g_contact.active && !g_contact.veh)
                               ? "No vehicle"
                               : SubVehInsValid() ? "Valid" : "None")
                        : "Not requested");
            break;
        case 6:
            label = "Registration";
            value.Add(p ? ((g_contact.active && !g_contact.veh)
                               ? "No vehicle"
                               : SubVehRegValid() ? "Valid"
                                                  : "Expired")
                        : "Not requested");
            break;
        default:
            label = "Times Stopped";
            if (p) value.Num(p->timesStopped);
            else value.Add("Not requested");
            break;
    }
}
