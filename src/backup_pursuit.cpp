// LSPDNX — Backup matrix + Better EMS + Pursuit.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Backup + EMS + Pursuit sections).
#include "core.h"
#include "menu.h"
#include "pullover.h"
#include "selftest.h"
#include "custody.h"
#include "duty.h"
#include "doorlock.h"
#include "backup_tables.h"
#include "dw_tables.h"
#include "loadout_tables.h"
#include "compulite_tables.h"
#include "data_tables.h"

// ===========================================================================
// Backup (BACKUP.md) — the LSPDFR backup matrix as a unit pipeline,
// on StarkillerVv's paged menu (prep section 0, as amended by the
// PR overhaul patch B1-B8).
//
// THE MENU IS INDEPENDENT: LB + D-pad Right opens it (Run()'s
// opener branch, on duty only) — never a main-menu page. While
// LB is held the plain D-pad Right contexts stand down (the
// StopPadJust LB term, DoorLock's, the Callout page opener's and
// HeadlightTick's), so the combo cannot fire a door, a stop page,
// a booking or the headlights on its way in. Pages (family 7):
//   17 Assist   — code is a row choice here only
//   18 Pursuit  — Code 3 by doctrine; pursuit rows ride the seam
//   19 Tactical — Code 3 by doctrine (SWAT / felony / packages)
//   20 Services — quiet arrivals (patch B8's Code 1 doctrine)
//   21 Units    — the Unit Manager (patch B1) + settings
// LB/RB cycle the five pages like every other menu; B closes.
//
// UNITS: the foundation matrix (backup.xml: 8 types x 6 regions)
// as amended to v2 by patch B4 — per-(type, region) spawn
// distance, weighted vehicle pools with pax_chance (a unit may
// bring a second officer), weighted ped pools — all baked into
// src/backup_tables.h by tools/gen_backup_tables.py, with the
// B3 capability flags (pursuit / felony_stop / code_2) per type.
// A unit spawns as its region's agency: the car is picked from
// the PR pool intersected with that agency's loadout fleet (so
// every unit car is a DLS fleet model), the officers from the
// PR ped pool intersected with the agency's loadout peds, armed
// from the agency loadout's inventory (plus PR's long-gun roll
// for patrol types). Services (EMS / Fire / Coroner) take their
// vehicle + crew straight from the PR divisions — an ambulance
// is not an agency fleet car.
//
// AI LIGHTS — the honest reconciliation: the DLS engine's writes
// are GLOBAL per carcols setting id and its instance binds to
// the player's vehicle, so per-vehicle choreography for AI cars
// does not exist on the proven contract. Code 3 units therefore
// run the STOCK siren show through natives — SET_VEHICLE_SIREN
// + unmuted at drive-in, off at park / dismiss — which is the
// model's own carcols sequencer, the same show the DLS engine
// choreographs for the player (and exactly what the original
// the original backup.sc shipped). Code 2 units run the same show
// with the sound muted (BACKUP MECHANICS #12, the Ultimate
// Backup model UB-INI:55); services are requested at Code 1
// and still run dark.
//
// PIPELINE per unit: request -> staged model load (one unit's
// models at a time, polled — never a blocking wait) -> spawn at
// a road node at the matrix distance -> drive in (code sets
// speed + driving mode + siren) -> park at a slot offset from
// the anchor (the player's position + heading at request) ->
// officers exit and take guard positions -> dismiss = back to
// the car, drive off, released to the game at range. Caps: 4
// ground units + 1 air. Supervision runs on a 250 ms cadence;
// nothing in this section scans per frame.
//
// REGISTRY HYGIENE (patch B1): the Units page lists backup
// units only, and Dismiss all sweeps THIS registry only — the
// section 20 tow and the Custody transport are separate
// subsystems with their own state and are never listed, never
// swept. Off-duty and player death tear the whole registry
// down (units are released, never deleted under the game).
//
// THE PURSUIT SEAM: page 2 and the auto-join logic are built
// against BackupSetPursuit() — a named state only the Pursuit
// build (next in the queue) may drive. Until it does, the page
// reports "No active pursuit" and its pursuit rows refuse;
// nothing here fakes a pursuit. Air support is live now (it
// orbits the dispatch anchor stored at request; BACKUP
// MECHANICS #7 took the player out of the anchor — a
// pursuit-flagged air unit orbits the suspect vehicle).
// Spike strip /
// roadblock rows are the Pursuit build's machinery per the
// preps; they sit dormant beside the seam. (Postscript: the
// Pursuit build drives the seam, and section 2b's roadblock
// engine requests its deploying units through this registry —
// see BackupRequestRoadblockUnit.)
// ===========================================================================

// --- Settings store (LXP11) --------------------------------------
// Two persisted toggles: auto-dispatch (prep section 5, default
// OFF) and hardcore pursuit joins (prep section 4, default OFF).
// The auto-panic settings (Deadly Weapons section 1) ride w[2]
// as a bit pack, armed by the w[3] sentinel: records written
// before the auto-panic build carry w[3] == 0 and unpack to
// the INI defaults already in the struct (Panic = true,
// Code3Backup = true, SwatBackup / NooseBackup = false).
constexpr uint32_t kBkPanicMagic = 0x4155504Eu; // "AUPN"
void BackupPack(const BackupStoreData& d, uint32_t* w, int32_t& n) {
    w[0] = uint32_t(d.autoDispatch);
    w[1] = uint32_t(d.hardcore);
    w[2] = uint32_t((d.autoPanic ? 1 : 0) | (d.pkgPatrol ? 2 : 0) |
                    (d.pkgSwat ? 4 : 0) | (d.pkgNoose ? 8 : 0));
    w[3] = kBkPanicMagic;
    n = 4;
}
bool BackupUnpack(const uint32_t* w, int32_t n, BackupStoreData& d) {
    if (n < 2) return false;
    // Check raw persisted values before narrowing to signed integers.
    if (w[0] > 1u || w[1] > 1u) return false;
    d.autoDispatch = int32_t(w[0]);
    d.hardcore = int32_t(w[1]);
    if (n >= 4 && w[3] == kBkPanicMagic) {
        if (w[2] & ~0xFu) return false;
        d.autoPanic = (w[2] & 1u) ? 1 : 0;
        d.pkgPatrol = (w[2] & 2u) ? 1 : 0;
        d.pkgSwat = (w[2] & 4u) ? 1 : 0;
        d.pkgNoose = (w[2] & 8u) ? 1 : 0;
    }
    return true;
}
BackupStore* g_backupStore = nullptr;

// --- Natives (probed once; every hash verified in dev_ng AND
// cross-checked: the SDK wrapper exists for each, and the spawn /
// drive / siren calls mirror shipped usage — the original
// backup.sc's CREATE_PED_INSIDE_VEHICLE + SET_VEHICLE_SIREN +
// TASK_VEHICLE_DRIVE_TO_COORD pattern, and this tree's custody /
// callout service machinery) --------------------------------------
struct BackupNatives {
    bool probed = false;
    bool guard = false;      // TASK_GUARD_CURRENT_POSITION
    bool heliMission = false; // TASK_HELI_MISSION
    bool searchlight = false; // SET_VEHICLE_SEARCHLIGHT
    bool inCombat = false;   // IS_PED_IN_COMBAT
    bool aimGun = false;     // TASK_AIM_GUN_AT_ENTITY
    bool goStraight = false; // TASK_GO_STRAIGHT_TO_COORD
    bool playAnim = false;   // TASK_PLAY_ANIM
    bool reqAnimDict = false; // REQUEST_ANIM_DICT
    bool hasAnimDict = false; // HAS_ANIM_DICT_LOADED
    bool zoneName = false;   // GET_NAME_OF_ZONE
    bool nodeHead = false;   // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
    // B5: the highway override reads the anchor node's property
    // flags (VNP_HIGHWAY = 64, commands_path.sch); the spawn
    // seat cap reads the vehicle's passenger count.
    bool nodeProps = false;  // GET_VEHICLE_NODE_PROPERTIES
    bool maxPax = false;     // GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS
    bool occluded = false;   // WOULD_ENTITY_BE_OCCLUDED
    bool clockHours = false; // GET_CLOCK_HOURS
    // Pursuit tactic driver profile (#10's latch;
    // DECISION 5's auto tactic drives it).
    bool drvAbility = false; // SET_DRIVER_ABILITY
    bool drvAggr = false;    // SET_DRIVER_AGGRESSIVENESS
    bool drvAggrGet = false; // GET_DRIVER_AGGRESSIVENESS
    // Auto-panic detection (Deadly Weapons section 1): the
    // trigger may only fire when ALL THREE resolve — a missed
    // probe means no auto-panic, never a spurious one.
    bool dmgBy = false;   // WEAPON::HAS_PED_BEEN_DAMAGED_BY_WEAPON
    bool dmgTime = false; // PED::GET_TIME_PED_DAMAGED_BY_WEAPON
    bool dmgClear = false; // WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE
};
BackupNatives g_bkn;
void ProbeBackupNatives() {
    if (g_bkn.probed) return;
    g_bkn.probed = true;
    auto has = [](uint64_t h) { return nativeIsAvailable(h); };
    g_bkn.guard = has(0x274a180d57a0d9a6ULL);
    g_bkn.heliMission = has(0x545c59578966d5b8ULL);
    g_bkn.searchlight = has(0xa132a7a6a765a696ULL);
    g_bkn.inCombat = has(0xced7266bab0bdc20ULL);
    g_bkn.aimGun = has(0x636b3584208a6d73ULL);
    g_bkn.goStraight = has(0x13c3030981ea7c3bULL);
    g_bkn.playAnim = has(0x49d97b076e3590acULL);
    g_bkn.reqAnimDict = has(0x8fb472886552d737ULL);
    g_bkn.hasAnimDict = has(0x6f940c2636c076adULL);
    g_bkn.zoneName = has(0x717dd0abf4a97737ULL);
    g_bkn.nodeHead = has(0x0fbea22dbe03ac23ULL);
    g_bkn.nodeProps = has(0x4c1eef24cf4b2752ULL);
    g_bkn.maxPax = has(0xadd893bd545be5fcULL);
    g_bkn.occluded = has(0x91194f9ab8ba4e66ULL);
    g_bkn.clockHours = has(0x09fc827691dace59ULL);
    g_bkn.drvAbility = has(0x7f3313f2f80dd857ULL);
    g_bkn.drvAggr = has(0x99bb016876efec17ULL);
    g_bkn.drvAggrGet = has(0xcde4e3726f4bd11dULL);
    g_bkn.dmgBy = has(0x6799f7dd0261990eULL);
    g_bkn.dmgTime = has(0x560e111ab28af995ULL);
    g_bkn.dmgClear = has(0xe095496a833d555cULL);
}

// EMS natives (moved up beside ProbeBackupNatives:
// BackupFreeUnit's coroner-camera cleanup reads the
// deleteObj flag, and it sits above the EMS section).
struct EmsNatives {
    bool probed;
    bool nearby;    // GET_PED_NEARBY_PEDS
    bool injured;   // IS_PED_INJURED
    bool ragdoll;   // IS_PED_RAGDOLL
    bool maxHealth; // GET_ENTITY_MAX_HEALTH
    bool setHealth; // SET_ENTITY_HEALTH
    bool setArmour; // SET_PED_ARMOUR
    bool turnFace;  // TASK_TURN_PED_TO_FACE_ENTITY
    bool onFire;    // FIRE::IS_ENTITY_ON_FIRE
    bool firePos;   // FIRE::GET_CLOSEST_FIRE_POS
    bool engHealth; // GET_VEHICLE_ENGINE_HEALTH
    bool pedType;   // GET_PED_TYPE
    bool delPed;    // DELETE_PED
    bool resurrect; // PED::RESURRECT_PED (Batch 2 B-6)
    bool causeDeath; // PED::GET_PED_CAUSE_OF_DEATH (Batch 2 B-7)
    bool spotLight; // GRAPHICS::DRAW_SPOT_LIGHT (Batch 2 B-7)
    bool stopFire;  // FIRE::STOP_FIRE_IN_RANGE (Batch 2 B-22)
    bool createObj; // OBJECT::CREATE_OBJECT (Batch 2 B-7 props)
    bool deleteObj; // ENTITY::DELETE_OBJECT (Batch 2 B-7 props)
};
EmsNatives g_emsn;
void ProbeEmsNatives() {
    if (g_emsn.probed) return;
    g_emsn.probed = true;
    g_emsn.nearby = nativeIsAvailable(0x46951d3186547c7aULL);
    g_emsn.injured = nativeIsAvailable(0xf68107c40359970cULL);
    g_emsn.ragdoll = nativeIsAvailable(0x32dcda1b2f8a0694ULL);
    g_emsn.maxHealth = nativeIsAvailable(0x72649caa101b626cULL);
    g_emsn.setHealth = nativeIsAvailable(0xf160248d9083ed0cULL);
    g_emsn.setArmour = nativeIsAvailable(0x495f6ebd50bcb090ULL);
    g_emsn.turnFace = nativeIsAvailable(0x529d306014d3c29aULL);
    g_emsn.onFire = nativeIsAvailable(0xef9410c312f2b117ULL);
    g_emsn.firePos = nativeIsAvailable(0xd0773d0c37d0a612ULL);
    g_emsn.engHealth = nativeIsAvailable(0x20e1198e4672f72dULL);
    g_emsn.pedType = nativeIsAvailable(0xbe07513d5933d805ULL);
    g_emsn.delPed = nativeIsAvailable(0x05cb75c0837196f9ULL);
    // Batch 2 B-6: RESURRECT_PED (dev_ng commands_ped.sch:3423).
    // B-7: GET_PED_CAUSE_OF_DEATH (dev_ng commands_ped
    // .sch:3819), the photograph flash DRAW_SPOT_LIGHT (dev_ng
    // commands_graphics.sch:355), and the prop pair
    // CREATE_OBJECT (dev_ng commands_object.sch:319) /
    // DELETE_OBJECT (dev_ng commands_entity.sch:1645).
    // B-22: STOP_FIRE_IN_RANGE (dev_ng commands_fire.sch:133,
    // "Extinguishes fires within the specified radius").
    g_emsn.resurrect = nativeIsAvailable(0x6adb1e9f1234cde6ULL);
    g_emsn.causeDeath = nativeIsAvailable(0x91947acf8b072be2ULL);
    g_emsn.spotLight = nativeIsAvailable(0xd86164ee7a432643ULL);
    g_emsn.stopFire = nativeIsAvailable(0x85050cac8798cdd0ULL);
    g_emsn.createObj = nativeIsAvailable(0x0e536d72ab30f4c8ULL);
    g_emsn.deleteObj = nativeIsAvailable(0x4bda5afd88c085ebULL);
}

// --- Registry ------------------------------------------------------
constexpr int32_t kBkGroundCap = 4;
constexpr int32_t kBkSlotCount = 5; // 0..3 ground, 4 = the air slot
constexpr int32_t kBkAirSlot = 4;
constexpr int32_t kBkSuperviseMs = 250;
// Unit states.
constexpr int32_t kBkFree = 0;
constexpr int32_t kBkLoading = 1;  // models streaming in (staged)
constexpr int32_t kBkEnroute = 2;  // driving to the park point
constexpr int32_t kBkOnScene = 3;  // parked, crew working
constexpr int32_t kBkLeaving = 4;  // dismissed: driving off
constexpr int32_t kBkAirborne = 5; // the air unit, on station

struct BackupUnit {
    bool used;
    int32_t type;  // kBk* (backup_tables.h)
    int32_t code;  // response code 1..3 (services store 1: B8)
    int32_t state; // kBk*
    int32_t agency;
    int32_t region;
    Vehicle veh;
    Ped driver;
    Ped pax; // second officer (pax roll), 0 = solo
    Ped dog; // K9 only, spawned at deploy
    // EXTENDED-SCAN B5 (X-12): crews are individuals. Officers
    // beyond the second ride in xcrew (ordinals 2 and 3);
    // crewModel/crewInv hold the PER-SEAT pick (model +
    // resolved inventory index) made at request — crewModel[0]
    // mirrors pedModel, crewModel[1] is the pax's own model.
    // loadoutIdx is the ONE loadout entry picked for the unit
    // (B-3); crewN the rolled crew size (B-2); dogModel the
    // division's own dog (B-9; 0 = shepherd default).
    // NOTE: no member initializers here (the struct's rule) —
    // BackupUnit() value-initialization zeroes the record, and
    // a non-trivial default ctor would put a static
    // initializer in the NRO (the build's ctor/dtor gate).
    Ped xcrew[2];
    uint32_t crewModel[4];
    int32_t crewInv[4];
    int32_t crewN;
    int32_t loadoutIdx;
    uint32_t dogModel;
    uint32_t vehModel;
    uint32_t pedModel;
    bool wantPax;
    bool pursuit;   // joined / requested for a pursuit (the seam)
    bool roadblock; // deployed BY the pursuit's roadblock engine
                    // (PURSUIT-PREP 2b): the anchor is the block
                    // spot, not the player, and the park point is
                    // custom (across the road at the spot)
    bool stopCtx;   // spawned FOR the live traffic stop: parks
                    // in the stop queue behind the officer's
                    // vehicle and is dismissed when that stop
                    // ends (a stop-born pursuit adopts it instead)
    int32_t stopSlot;  // queue index within the stop
    int32_t stopStamp; // the owning stop's startedAt
    bool customPark;
    float cpX, cpY, cpZ, cpH; // the custom park point + heading
    bool deployed;  // crew out + guard tasks issued
    bool guardA;    // driver guard task issued
    bool guardB;    // pax guard task issued
    bool guardC;    // third officer guard task issued (B5)
    bool guardD;    // fourth officer guard task issued (B5)
    int32_t assistAt; // next targeted-assist check
    bool sirenOn;
    bool lightSet;  // searchlight state (air)
    float ax, ay, az, ah;       // anchor (player at request)
    float parkX, parkY, parkZ, parkH; // park point
    float guardX, guardY, guardZ;     // driver guard point
    int32_t stageAt;   // state entry / next stage time
    int32_t deadline;  // current stage's timeout
    int32_t retried;   // drive-in re-task count
    int32_t workStage; // services: 0 travel, 1 working, 2 done
    int32_t workAt;    // services: work timer
    // Batch 2 B-7 (coroner beats): 0 not started, 1 photo,
    // 2 tend, 3 tending. corAt stamps the photo start (flashes
    // at +1000/+2500/+4000 ms); corFlash counts the flashes
    // fired; corCam is the photo camera prop (0 = none).
    int32_t corStage;
    int32_t corAt;
    int32_t corFlash;
    Object corCam;
    // Better EMS: this unit is fielded by an EMS incident and
    // the incident machine owns its crew on scene (the generic
    // service timer does not run for it).
    bool ems;
    int32_t emsRole;   // 0 none, 1 ambulance, 2 firetruck
    int32_t emsSerial; // the incident serial it belongs to
    int32_t emsBand;   // last enroute speed band issued (0 none)
    int32_t arrBand;   // arrival ramp band last issued for a
                       // non-EMS drive-in (0 cruise, 1 approach,
                       // 2 final) — BACKUP MECHANICS #2
    // Spawn placement (BACKUP MECHANICS #5): the accepted spawn
    // point of this unit, recorded at spawn. While the unit
    // lives, other units' spawn picks reject a node (or a raw
    // fallback point) within 5 m of it — no two units ever
    // materialise on the same spot. Cleared with the slot by
    // BackupFreeUnit's struct reset.
    float spawnX, spawnY;
    bool spawnSet;
    // Intercept-ahead join (BACKUP MECHANICS #9): set at
    // spawn when this pursuit unit's 85% front roll won — it
    // materialised on a node ahead of the suspect and runs
    // the intercept course in supervision until it merges
    // into the chase (the suspect reaches it, or it enters
    // the follow's engage radius). Cleared with the slot by
    // the struct resets.
    bool intercept;
    // Pursuit tactic profile (DECISION 5, 2026-11-14;
    // the latch itself is BACKUP MECHANICS #10's): the
    // auto tactic's driver profile is latched on this
    // unit's driver — tacticAggr holds the driver's
    // pre-profile aggressiveness, restored when the
    // profile comes off (the pursuit ending under the
    // unit); tacticApplied is the tactic whose
    // aggressiveness the driver currently carries
    // (-1 = none). Cleared with the slot by the struct
    // resets.
    bool tacticBox;
    float tacticAggr;
    int32_t tacticApplied; // read only while tacticBox
    // Departure control (Better EMS hospital run / slow
    // return), set on the unit before it is dismissed: mode 0 =
    // the stock wander home (18), 1 = drive to the dep point at
    // depSpeed and hold for the owner (depArrived), 2 = wander
    // at depSpeed. releaseFar 0 = the stock 130 m.
    int32_t departMode;
    float depX, depY, depZ, depSpeed;
    bool depArrived;
    float releaseFar;
    Blip blip;
};

struct BackupState {
    BackupUnit units[kBkSlotCount];
    bool storeAdopted;
    int32_t superviseAt;
    // Stop context: a fled stop end defers its units' dismissal
    // to the pursuit transfer's verdict (0 = no deferral live).
    int32_t stopEndPendingAt;
    int32_t stopEndStamp; // the fled stop's startedAt
    // Partner (prep section 3): one persistent officer, his own
    // slot outside the unit cap.
    bool partnerOn;
    int32_t partnerStage; // 0 none, 1 loading, 2 active, 3 leaving
    Ped partnerPed;
    uint32_t partnerModel;
    int32_t partnerAgency;
    int32_t partnerInv; // B5: his loadout entry's inventory
    int32_t partnerAt;      // cadence timer
    int32_t partnerSeatAt;  // enter-vehicle warp fallback timer
    Vehicle partnerVeh;     // vehicle he is riding in (player's)
    bool partnerGuarding;   // holding a position (stop / prisoner)
    Blip partnerBlip;       // blip variety (2026-11-14): the
                            // catalogue's partner icon on the
                            // partner ped while he is active
                            // (stage 2); the partner tick keeps it
    // Felony stop (patch B5).
    bool felonyActive;
    int32_t felonyStage; // 0 boxing, 1 ordering out, 2 complete
    Vehicle felonyVeh;
    Ped felonyOcc[4];
    int32_t felonyOccCount;
    int32_t felonyCur; // occupant being ordered out now
    int32_t felonyAt;  // stage timer
    int32_t felonyOccDue[4]; // B-04: per-occupant exit deadline,
                             // stamped when he is ordered out
    bool felonyMoved[kBkSlotCount]; // units sent to box points
    // K9 search (patch B6): one search at a time.
    bool k9Busy;
    Ped k9Dog;
    Ped k9Subject;   // ped subject (0 = vehicle search)
    Vehicle k9Veh;   // vehicle subject
    int32_t k9Stage; // 0 to subject, 1 indicating, 2 returning
    int32_t k9At;
    bool k9Found;
    // Batch 2 (BF5, B-11): the stop-side arrest is still
    // owed on a contraband find whose first attempt was
    // refused retryably (officer out of verb range, or the
    // custody table full) — the return leg retries it each
    // beat until it lands or the search ends. Cleared
    // wherever the search ends.
    bool k9ArrestPending;
    // Coroner report (patch B7): posted ~40 s after the coroner
    // unit clears the scene.
    bool reportPending;
    int32_t reportAt;
    uint32_t reportSeed;
    int32_t reportGender;
    bool reportNamed;
    int32_t reportCause; // Batch 2 B-7: -1 = the legacy
        // seed%5 canned text; else an index into
        // kEmsCoronerCause (the body's real cause of death).
    // Auto-dispatch suggestion (prep section 5): live for 30 s
    // after a mapped callout is accepted with the toggle OFF.
    bool suggLive;
    int32_t suggArch;
    int32_t suggCount;
    int32_t suggAt;
    // The pursuit seam (driven ONLY by the Pursuit build).
    bool pursuitActive;
    Ped pursuitPed;
    Vehicle pursuitVeh;
    bool pursuitEscalated;
    int32_t pursuitSince;
    int32_t nextJoinAt;
    int32_t airJoinFor; // pursuitSince the air join already served
    // Auto-panic (Deadly Weapons section 1): vitals baseline +
    // attribution state for the 250 ms supervision beat.
    bool panicArmed;     // baselines valid (probes passed, on duty)
    int32_t panicVitals; // last sampled health + armour
    int32_t panicConsumed; // freshest weapon-damage time consumed
    int32_t panicLastAt;   // GET_GAME_TIMER of the last dispatch
};
BackupState g_bk;

// Crew access by ordinal (B5): ordinal 0 is the driver, 1 the
// pax, 2/3 the extra officers in xcrew. Every crew-wide loop
// (ownership, release, deploy, guard, boarding, down watch)
// walks ordinals through these two so a 3- or 4-officer unit
// is covered everywhere a 2-officer unit is.
Ped BackupUnitOfficer(const BackupUnit& u, int32_t ord) {
    switch (ord) {
        case 0: return u.driver;
        case 1: return u.pax;
        case 2: return u.xcrew[0];
        default: return u.xcrew[1];
    }
}
void BackupUnitSetOfficer(BackupUnit& u, int32_t ord, Ped p) {
    switch (ord) {
        case 0: u.driver = p; break;
        case 1: u.pax = p; break;
        case 2: u.xcrew[0] = p; break;
        default: u.xcrew[1] = p; break;
    }
}
// The guard-issued flag for an ordinal (guardA..guardD).
bool& BackupUnitGuardFlag(BackupUnit& u, int32_t ord) {
    switch (ord) {
        case 0: return u.guardA;
        case 1: return u.guardB;
        case 2: return u.guardC;
        default: return u.guardD;
    }
}

// Contact exclusion (the doctrine): a backup crew member, the
// partner, or a backup vehicle is never a contact candidate —
// the units' own systems own them.
bool BackupPedOwned(Ped ped) {
    if (!ped) return false;
    if (g_bk.partnerPed == ped) return true;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (!u.used) continue;
        for (int32_t ord = 0; ord < 4; ++ord)
            if (BackupUnitOfficer(u, ord) == ped) return true;
        if (u.dog == ped) return true;
    }
    return false;
}
bool BackupVehOwned(Vehicle veh) {
    if (!veh) return false;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (u.used && u.veh == veh) return true;
    }
    return false;
}

// Better EMS (defined with the EMS machine below): teardown
// releases the incident's patients + zone with the registry,
// and the coroner's work body prefers an EMS-registered
// deceased patient over the callout body.
void EmsTeardown();
Ped EmsCoronerBodyPed();

void BackupLog(const char* what, int32_t a, int32_t b) {
    StrBuf line;
    line.Add("backup ");
    line.Add(what);
    line.Add(" ");
    line.Num(a);
    line.Add(" ");
    line.Num(b);
    StopLogCp(line.buf);
    g_stationLogDirty = true;
}

// --- Pure helpers (shared by the runtime and the PHASE10 dry
// runs; no natives below this line until BackupRegionAt) --------
bool BackupZoneEq(const char* a, const char* b) {
    // Case-insensitive id compare (the CalloutZoneFind pattern:
    // regions.xml carries case variants of the same zone ids).
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca = char(ca - 'a' + 'A');
        if (cb >= 'a' && cb <= 'z') cb = char(cb - 'a' + 'A');
        if (ca != cb) return false;
        ++a; ++b;
    }
    return !*a && !*b;
}
int32_t BackupRegionForZone(const char* zone) {
    if (!zone) return kBkRegCity;
    for (int32_t i = 0; i < kBackupZoneCount; ++i)
        if (BackupZoneEq(zone, kBackupZones[i].zone))
            return kBackupZones[i].region;
    return kBkRegCity; // unknown zone: the city answers (documented)
}
int32_t BackupAgencyFor(int32_t type, int32_t region) {
    if (type < 0 || type >= kBkTypeCount) return 0;
    if (region < 0 || region >= kBkRegionCount) region = kBkRegCity;
    return kBackupMatrix[type][region];
}
// B-7 (EXTENDED-SCAN X-12): backup.xml's StatePatrol carries a
// <HIGHWAY><Agency>sahp</Agency></HIGHWAY> element — "Override
// for highways in the game, as they do not have their own
// zone" — which the port dropped (region resolution was
// zone-name only, so the override could never fire). Pure seam:
// on a highway the StatePatrol agency is SAHP whatever the
// zone's region says; every other type, and every off-highway
// request, keeps the matrix answer. All request paths resolve
// through BackupResolveAgency below, so the override applies
// at the one seam for every unit type.
constexpr int32_t kBkHighwayAgency = 2; // "sahp" (kAgencies order)
int32_t BackupAgencyHighway(int32_t type, int32_t agency,
                            bool highway) {
    if (highway && type == kBkStatePatrol) return kBkHighwayAgency;
    return agency;
}
// Is the point on a highway node? The closest vehicle node's
// property flags carry VNP_HIGHWAY = 64 (dev_ng
// commands_path.sch, VEHICLE_NODE_PROPERTIES). Probe-gated
// like every backup native: no probe, no override.
bool BackupPointOnHighway(float x, float y, float z) {
    ProbeBackupNatives();
    if (!g_bkn.nodeHead || !g_bkn.nodeProps) return false;
    Vector3 node;
    float heading = 0.0f;
    if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
            MakeVec(x, y, z), &node, &heading, 1, 3.0f, 0.0f))
        return false;
    int32_t density = 0, flags = 0;
    if (!PATH::GET_VEHICLE_NODE_PROPERTIES(node, &density, &flags))
        return false;
    return (flags & 64) != 0;
}
// The one agency resolution every request path uses: matrix
// first, highway override at the same seam.
int32_t BackupResolveAgency(int32_t type, int32_t region, bool highway) {
    return BackupAgencyHighway(type, BackupAgencyFor(type, region),
                               highway);
}
bool BackupTypeFlag(int32_t type, int32_t bit) {
    if (type < 0 || type >= kBkTypeCount) return false;
    return (kBackupTypeFlags[type] & bit) != 0;
}
// Weighted pick over a pool of up to 4 (roll in [0, total)).
int32_t BackupWeightedPick(const int32_t* weights, int32_t count,
                           int32_t roll) {
    int32_t total = 0;
    for (int32_t i = 0; i < count; ++i)
        if (weights[i] > 0) total += weights[i];
    if (total <= 0) return -1;
    int32_t r = roll % total;
    if (r < 0) r += total;
    for (int32_t i = 0; i < count; ++i) {
        if (weights[i] <= 0) continue;
        if (r < weights[i]) return i;
        r -= weights[i];
    }
    return -1;
}
// Slot rules on a registry array (the runtime passes g_bk.units;
// the self-test passes a local array): ground types take slots
// 0..3, air types slot 4. Returns -1 at cap.
bool BackupIsAirType(int32_t type) {
    return type == kBkLocalAir || type == kBkNooseAir;
}
int32_t BackupFindSlot(const BackupUnit* units, int32_t type) {
    if (BackupIsAirType(type))
        return units[kBkAirSlot].used ? -1 : kBkAirSlot;
    for (int32_t i = 0; i < kBkGroundCap; ++i)
        if (!units[i].used) return i;
    return -1;
}
int32_t BackupCountState(const BackupUnit* units, bool onScene) {
    int32_t n = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (!units[i].used) continue;
        const bool os = units[i].state == kBkOnScene ||
                        units[i].state == kBkAirborne;
        if (os == onScene) ++n;
    }
    return n;
}

// --- Region + picks ------------------------------------------------
int32_t BackupPlayerRegion(Ped ped) {
    ProbeBackupNatives();
    if (!g_bkn.zoneName || !ped) return kBkRegCity;
    Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, true);
    const char* zid = ZONE::GET_NAME_OF_ZONE(p);
    return BackupRegionForZone(zid);
}
bool BackupModelInAgencyFleet(int32_t agency, uint32_t model) {
    if (agency < 0 || agency >= 16) return false;
    const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
    for (int32_t l = 0; l < def.count; ++l)
        for (int32_t v = 0; v < def.items[l].vehicleCount; ++v)
            if (def.items[l].vehicles[v] == model) return true;
    return false;
}
bool BackupIsServiceType(int32_t type) {
    return type == kBkAmbulance || type == kBkFiretruck ||
           type == kBkCoroner;
}
// The unit's vehicle: PR pool weighted, intersected with the
// agency fleet for patrol-family types; services and air take
// the pool as written. Fallback: the agency's first loadout
// fleet, equal weights, pax 25. Returns false only when no
// source has any vehicle at all.
bool BackupPickVehicle(int32_t type, int32_t region, int32_t agency,
                       int32_t roll, uint32_t& modelOut,
                       int32_t& paxOut) {
    const BackupDivDef& div = kBackupDivs[type][region];
    const bool direct = BackupIsServiceType(type) ||
                        BackupIsAirType(type);
    int32_t w[4];
    int32_t idx[4];
    int32_t m = 0;
    for (int32_t i = 0; i < 4; ++i) {
        if (!div.vehModel[i]) continue;
        if (!direct && !BackupModelInAgencyFleet(agency,
                                                 div.vehModel[i]))
            continue;
        idx[m] = i;
        w[m] = div.vehWeight[i];
        ++m;
    }
    if (m > 0) {
        const int32_t pick = BackupWeightedPick(w, m, roll);
        if (pick >= 0) {
            modelOut = div.vehModel[idx[pick]];
            paxOut = div.vehPax[idx[pick]];
            return true;
        }
    }
    if (agency >= 0 && agency < 16) {
        const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
        for (int32_t l = 0; l < def.count; ++l) {
            if (def.items[l].vehicleCount <= 0) continue;
            int32_t total = 0;
            for (int32_t v = 0; v < def.items[l].vehicleCount; ++v)
                total += 1;
            int32_t r = roll % total;
            if (r < 0) r += total;
            modelOut = def.items[l].vehicles[r];
            paxOut = 25;
            return true;
        }
    }
    return false;
}
// Backup officers dress as vanilla cops (StarkillerVv,
// 2026-10-19): the freemode pair can never do that — spawned
// bare, the engine dresses them in randomized civilian clothing
// (the blue-tee-and-jeans unit in his photo) — so they are never
// backup candidacy, in either pick stage below. The player's own
// freemode officer is dressed by the locker and is never picked
// through here; this exclusion lives only in this picker.
bool BackupIsFreemodePed(uint32_t model) {
    return model == 0x705E61F2u ||  // mp_m_freemode_01
           model == 0x9C9EFFD8u;    // mp_f_freemode_01
}
// True when the agency's loadouts name at least one
// non-freemode ped — an NPC officer roster the BackupPickPed
// intersection can match against. Three agencies in agency.xml
// (LSPD, NOOSE, NOOSE ASU) staff their loadouts with ONLY the
// freemode pair: those lists dress the PLAYER's character in
// the locker, they are not an NPC roster. Intersecting a
// division pool against them empties the pool completely, and
// the loadout-0 fallback — all freemode, all excluded by the
// rule above — cannot rescue it, so every non-service unit
// those agencies answer for denied as "no officer staffed"
// (downtown LSPD patrol + K9 on hardware, 2026-11-14). For
// such an agency the intersection term is vacuous: the PR
// division pool is the staffing intent and stands as written.
// An out-of-range agency keeps the intersection (returns
// true), so the guard changes nothing off the known map.
bool BackupAgencyHasNpcRoster(int32_t agency) {
    if (agency < 0 || agency >= 16) return true;
    const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
    for (int32_t l = 0; l < def.count; ++l)
        for (int32_t p = 0; p < def.items[l].pedCount; ++p)
            if (!BackupIsFreemodePed(def.items[l].peds[p].model))
                return true;
    return false;
}
// The unit's officer model: PR ped pool weighted, intersected
// with the agency's loadout peds where the agency keeps an NPC
// roster (BackupAgencyHasNpcRoster); fallback = loadout 0's
// peds.
bool BackupPickPed(int32_t type, int32_t region, int32_t agency,
                   int32_t roll, uint32_t& modelOut) {
    const BackupDivDef& div = kBackupDivs[type][region];
    int32_t idx[3];
    int32_t w[3];
    int32_t m = 0;
    for (int32_t i = 0; i < 3; ++i) {
        if (!div.pedModel[i]) continue;
        if (BackupIsFreemodePed(div.pedModel[i])) continue;
        // Seeded true when the agency has no NPC roster to
        // intersect against (BackupAgencyHasNpcRoster): the
        // pool entry then stands on its own merits, exactly
        // as a service type's entry does below.
        bool inLoadout = !BackupAgencyHasNpcRoster(agency);
        if (agency >= 0 && agency < 16) {
            const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
            for (int32_t l = 0; l < def.count && !inLoadout; ++l)
                for (int32_t p = 0; p < def.items[l].pedCount; ++p)
                    if (def.items[l].peds[p].model == div.pedModel[i])
                        inLoadout = true;
        }
        if (!inLoadout && !BackupIsServiceType(type)) continue;
        idx[m] = i;
        w[m] = div.pedWeight[i];
        ++m;
    }
    if (m > 0) {
        const int32_t pick = BackupWeightedPick(w, m, roll);
        if (pick >= 0) {
            modelOut = div.pedModel[idx[pick]];
            return true;
        }
    }
    if (agency >= 0 && agency < 16) {
        const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
        if (def.count > 0 && def.items[0].pedCount > 0) {
            const int32_t n = def.items[0].pedCount;
            int32_t r = roll % n;
            if (r < 0) r += n;
            // Scan from the rolled slot, wrapping: the first
            // non-freemode ped wins. A loadout 0 of freemode peds
            // only falls through to the request path's "no
            // officer staffed in this region" denial — honest,
            // and better than a civilian in a marked unit.
            for (int32_t k = 0; k < n; ++k) {
                const uint32_t cand = def.items[0].peds[(r + k) % n].model;
                if (BackupIsFreemodePed(cand)) continue;
                modelOut = cand;
                return true;
            }
        }
    }
    return false;
}
// --- B5 crew picks (EXTENDED-SCAN X-12) ----------------------
// One loadout entry is picked per unit and binds vehicle +
// peds + inventory + crew size together, the way PC crews a
// unit from one template. The pick preserves the shipped
// resolution order: the unit's vehicle (already picked from
// the region division pool) selects the FIRST loadout, in
// agency order, whose vehicle list holds it — the same scan
// the shipped vehicle fallback runs — and loadout 0, the
// shipped ped/inventory fallback home, answers when no
// loadout holds the vehicle.
int32_t BackupPickLoadout(int32_t agency, uint32_t vehModel) {
    if (agency < 0 || agency >= 16) return -1;
    const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
    if (vehModel != 0) {
        for (int32_t l = 0; l < def.count; ++l)
            for (int32_t v = 0; v < def.items[l].vehicleCount; ++v)
                if (def.items[l].vehicles[v] == vehModel) return l;
    }
    return def.count > 0 ? 0 : -1;
}
// Crew size from the picked loadout's NumPeds (B-2): a
// uniform roll in [min, max], clamped to the 4-officer crew
// the unit record holds. The spawn seat cap applies on top.
int32_t BackupCrewSizeRoll(int32_t agency, int32_t loadoutIdx,
                           int32_t roll) {
    if (agency < 0 || agency >= 16 || loadoutIdx < 0) return 1;
    const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
    if (loadoutIdx >= def.count) return 1;
    const LoadoutDef& lo = def.items[loadoutIdx];
    int32_t mn = lo.numPedsMin, mx = lo.numPedsMax;
    if (mn < 1) mn = 1;
    if (mx < mn) mx = mn;
    if (mn > 4) mn = 4;
    if (mx > 4) mx = 4;
    const int32_t span = mx - mn + 1;
    int32_t r = roll % span;
    if (r < 0) r += span;
    return mn + r;
}
constexpr int32_t kBkMaxLoadoutPeds = 16;
// Entry weights under the agency.xml chance rule: when any
// entry of the loadout carries a chance, chances are the
// weights (an entry without one weighs 0); when none does,
// every entry weighs 1 (equal shares).
void BackupEntryWeights(const LoadoutDef& lo, int32_t* wOut) {
    bool any = false;
    const int32_t n = lo.pedCount < kBkMaxLoadoutPeds
                          ? lo.pedCount
                          : kBkMaxLoadoutPeds;
    for (int32_t p = 0; p < n; ++p)
        if (lo.peds[p].chance > 0) any = true;
    for (int32_t p = 0; p < n; ++p)
        wOut[p] = any ? lo.peds[p].chance : 1;
}
bool BackupModelInDivPool(int32_t type, int32_t region,
                          uint32_t model) {
    const BackupDivDef& div = kBackupDivs[type][region];
    for (int32_t i = 0; i < 3; ++i)
        if (div.pedModel[i] == model) return true;
    return false;
}
// Per-seat crew pick (B-1): each seat rolls its OWN entry, so
// two officers of one unit are individuals, not twins. The
// seat's inventory binds to its entry (B-3).
bool BackupPickCrewSeat(int32_t type, int32_t region,
                        int32_t agency, int32_t loadoutIdx,
                        int32_t roll, uint32_t& modelOut,
                        int32_t& invOut) {
    const LoadoutDef* lo = nullptr;
    if (agency >= 0 && agency < 16) {
        const AgencyLoadoutsDef& def = kAgencyLoadouts[agency];
        if (loadoutIdx >= 0 && loadoutIdx < def.count)
            lo = &def.items[loadoutIdx];
    }
    if (lo) {
        // (a) The loadout's own entries that the region pool
        // also fields, weighed by entry chance.
        int32_t idx[kBkMaxLoadoutPeds];
        int32_t w[kBkMaxLoadoutPeds];
        int32_t allW[kBkMaxLoadoutPeds];
        BackupEntryWeights(*lo, allW);
        int32_t m = 0;
        for (int32_t p = 0; p < lo->pedCount && p < kBkMaxLoadoutPeds;
             ++p) {
            if (BackupIsFreemodePed(lo->peds[p].model)) continue;
            if (!BackupModelInDivPool(type, region,
                                      lo->peds[p].model))
                continue;
            idx[m] = p;
            w[m] = allW[p];
            ++m;
        }
        if (m > 0) {
            const int32_t pick = BackupWeightedPick(w, m, roll);
            if (pick >= 0) {
                const LoadoutPedDef& e = lo->peds[idx[pick]];
                modelOut = e.model;
                invOut = e.inventory >= 0
                             ? e.inventory
                             : ResolveInventory(agency, loadoutIdx);
                return true;
            }
        }
    }
    // (b) The shipped staffing pick (division pool, loadout-0
    // fallback — the 2026-11-14 staffing fix lives there);
    // the officer's inventory binds back into the picked
    // loadout: the entry for his model, weighed by chance
    // when the loadout splits a model across inventories
    // (patrol vs patrol_stun), else the loadout resolution.
    uint32_t model = 0;
    if (!BackupPickPed(type, region, agency, roll, model))
        return false;
    modelOut = model;
    invOut = -1;
    if (lo) {
        int32_t idx[kBkMaxLoadoutPeds];
        int32_t w[kBkMaxLoadoutPeds];
        int32_t allW[kBkMaxLoadoutPeds];
        BackupEntryWeights(*lo, allW);
        int32_t m = 0;
        for (int32_t p = 0; p < lo->pedCount && p < kBkMaxLoadoutPeds;
             ++p) {
            if (lo->peds[p].model != model) continue;
            if (lo->peds[p].inventory < 0) continue;
            idx[m] = p;
            w[m] = allW[p];
            ++m;
        }
        if (m > 0) {
            const int32_t pick = BackupWeightedPick(w, m, roll);
            if (pick >= 0) invOut = lo->peds[idx[pick]].inventory;
        }
    }
    if (invOut < 0)
        invOut = ResolveInventory(agency,
                                  loadoutIdx >= 0 ? loadoutIdx : 0);
    return true;
}
// Arm an officer from HIS OWN loadout entry's inventory
// (B-3/B-5): the inventory index was resolved at pick time by
// BackupPickCrewSeat — the entry's inventory where the entry
// names one, else the picked loadout's resolution, else the
// agency default. The old model-match scan across every
// loadout (last match wins) and the independent patrol long-
// gun dice are gone: a unit's weapons are its loadout's
// weapons, nothing re-derived at spawn.
void BackupArmOfficer(Ped officer, int32_t agency, int32_t invIdx) {
    if (invIdx < 0 || invIdx >= kInventoryCount)
        invIdx = ResolveInventory(agency, 0);
    const InventoryDef& inv = kInventories[invIdx];
    for (int i = 0; i < inv.weaponCount; ++i) {
        const InvWeaponDef& w = inv.weapons[i];
        WEAPON::GIVE_WEAPON_TO_PED(officer, w.weapon, w.ammo, false,
                                   false);
        for (int c = 0; c < w.compCount; ++c)
            WEAPON::GIVE_WEAPON_COMPONENT_TO_PED(
                officer, w.weapon, int32_t(w.comp[c]));
    }
    if (inv.stunWeapon)
        WEAPON::GIVE_WEAPON_TO_PED(officer, inv.stunWeapon, 100,
                                   false, false);
    PED::SET_PED_ARMOUR(officer, inv.armor > 0 ? inv.armor : 100);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(officer,
                                         int32_t(kRelGroupCop));
    if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(officer, true);
    if (g_sn.blockEvents)
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(officer, true);
}

// --- Spawn geometry --------------------------------------------------
// A road node at about the matrix distance, searched on bearings
// BEHIND the anchor heading first (units arrive from behind the
// officer, never materialise in front of a scene). Fallback: the
// raw offset point with a ground-Z probe (the service pattern).
//
// BACKUP MECHANICS #5 (spawn bearing rotation + node exclusivity:
// PC's quadrant spreading, LSPDFR-BM:4087, and used-node rule,
// :4543, approximated inside this bearing system). For a registry
// unit (selfSlot >= 0) the bearing order is rotated by the number
// of other active units, so simultaneous units do not all arrive
// from the same sector, and a candidate node already used as a
// live unit's spawn point is rejected for the next bearing. The
// accepted point (node or fallback) is recorded on the unit; the
// record lives and dies with the slot. selfSlot < 0 (the
// partner's on-foot spawn — a single officer outside the unit
// registry) keeps the pre-#5 behaviour exactly: unrotated order,
// no exclusivity, no record.
// Number of registry units other than selfSlot currently live
// (used slots: staged, enroute, on scene, airborne, leaving).
int32_t BackupActiveUnitCount(int32_t selfSlot) {
    int32_t n = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (i == selfSlot) continue;
        if (g_bk.units[i].used) ++n;
    }
    return n;
}
// Number of other live GROUND units (slots 0..kBkGroundCap-1
// with used == true). BACKUP MECHANICS #6's count ("per active
// ground unit"): the air slot is not a ground unit and never
// counts here — #5's rotation count above deliberately differs
// (it counts every live registry unit, air included).
int32_t BackupActiveGroundUnitCount(int32_t selfSlot) {
    int32_t n = 0;
    for (int32_t i = 0; i < kBkGroundCap; ++i) {
        if (i == selfSlot) continue;
        if (g_bk.units[i].used) ++n;
    }
    return n;
}
// True when the point (x, y) is a live unit's recorded spawn
// point (within 5 m, 2D — a car length: the same spot).
bool BackupSpawnPointClaimed(int32_t selfSlot, float x, float y) {
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (i == selfSlot) continue;
        const BackupUnit& o = g_bk.units[i];
        if (!o.used || !o.spawnSet) continue;
        const float dx = x - o.spawnX, dy = y - o.spawnY;
        if (dx * dx + dy * dy < 25.0f) return true;
    }
    return false;
}
// BACKUP MECHANICS #8 (spawn occlusion guard: PC's
// occluded-node predicate, LSPDFR-BM:4614, whose PC-side probe
// internals are UNVERIFIABLE; the port equivalent is the
// purpose-built WOULD_ENTITY_BE_OCCLUDED — dev_ng
// commands_entity.sch, registered in the game binary at the
// same hash, SDK wrapper ENTITY::WOULD_ENTITY_BE_OCCLUDED. The
// game implementation builds the vehicle model's bounding box
// at the candidate point and returns !COcclusion::IsBoxVisible:
// true only when the box is off the gameplay camera's screen or
// hidden behind world geometry in the Hi-Z buffer — exactly
// "the player cannot currently see this point". Synchronous
// BOOL, so it runs inline at the pick; no async shape test and
// no supervision state. Feasibility report:
// docs/BACKUP-MECH-08-OCCLUSION-REPORT.md.) For a registry
// unit, a node the
// vehicle would be VISIBLE at is rejected for the next bearing.
// If every valid node is visible, the first visible node in
// rotated order is accepted anyway (a road node in view beats
// the off-road raw point, and the guaranteed spawn stands —
// LSPDFR's retry-forever model stays rejected per the Axis 1
// ruling); the raw-point fallback below is unchanged and is
// reached only when no node was valid at all. The partner
// (selfSlot < 0) keeps pre-#8 behaviour exactly, like #5: his
// spawn is beside the officer by design. If the native is not
// available on the host, the guard is off and the pick is
// byte-for-byte the pre-#8 pick.
bool BackupFindSpawnNode(float ax, float ay, float az, float ah,
                         float dist, Vector3& out, float& outH,
                         int32_t selfSlot) {
    ProbeBackupNatives();
    static const float kBearings[7] = {180.0f, 140.0f, 220.0f,
                                       100.0f, 260.0f, 60.0f, 300.0f};
    const int32_t rot = selfSlot >= 0
                            ? BackupActiveUnitCount(selfSlot) % 7
                            : 0;
    const bool occGuard = selfSlot >= 0 && g_bkn.occluded;
    const uint32_t occModel =
        selfSlot >= 0 ? g_bk.units[selfSlot].vehModel : 0;
    auto acceptNode = [&](const Vector3& node, float h) {
        out = node;
        outH = h;
        if (selfSlot >= 0) {
            BackupUnit& self = g_bk.units[selfSlot];
            self.spawnX = node.x;
            self.spawnY = node.y;
            self.spawnSet = true;
        }
        return true;
    };
    if (g_bkn.nodeHead) {
        bool haveVisible = false;
        Vector3 visibleNode;
        float visibleH = 0;
        for (int32_t t = 0; t < 7; ++t) {
            const float ang =
                (ah + kBearings[(rot + t) % 7]) * 0.017453292f;
            const float tx = ax + DoorSin(ang) * dist;
            const float ty = ay + DoorCos(ang) * dist;
            Vector3 node;
            float h = 0;
            if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                    MakeVec(tx, ty, az), &node, &h, 1, 3.0f, 0.0f))
                continue;
            const float dx = node.x - ax, dy = node.y - ay;
            const float dd = DoorSqrt(dx * dx + dy * dy);
            if (dd < dist * 0.45f) continue; // too close to count
            if (selfSlot >= 0 &&
                BackupSpawnPointClaimed(selfSlot, node.x, node.y))
                continue; // a live unit spawned on this node
            if (occGuard &&
                !ENTITY::WOULD_ENTITY_BE_OCCLUDED(occModel, node,
                                                  false)) {
                // The unit would pop in in plain sight here:
                // remember the first such node as the
                // degradation and try the next bearing.
                if (!haveVisible) {
                    haveVisible = true;
                    visibleNode = node;
                    visibleH = h;
                }
                continue;
            }
            return acceptNode(node, h);
        }
        // Every valid node was visible: take the first one in
        // rotated order rather than degrade to the raw point.
        if (haveVisible) return acceptNode(visibleNode, visibleH);
    }
    // Fallback: the raw offset point with a ground-Z probe. The
    // point follows the same rotated order — the first bearing
    // whose point is not a live unit's recorded spawn point. If
    // every bearing is claimed (unreachable under the 4-ground
    // cap: at most four records can exist), the first rotated
    // bearing is used regardless — the guaranteed spawn stands
    // (the comparison's Axis 1 ruling: the fallback is
    // deliberate and kept).
    float fx = 0, fy = 0;
    for (int32_t t = 0; t < 7; ++t) {
        const float ang =
            (ah + kBearings[(rot + t) % 7]) * 0.017453292f;
        const float x = ax + DoorSin(ang) * dist;
        const float y = ay + DoorCos(ang) * dist;
        if (t == 0) { fx = x; fy = y; }
        if (selfSlot >= 0 &&
            BackupSpawnPointClaimed(selfSlot, x, y))
            continue;
        fx = x;
        fy = y;
        break;
    }
    float z = az;
    if (g_sn.groundZ) {
        float gz = 0;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(MakeVec(fx, fy, az + 40.0f),
                                            &gz, false, false))
            z = gz;
    }
    out = MakeVec(fx, fy, z);
    outH = ah;
    if (selfSlot >= 0) {
        BackupUnit& self = g_bk.units[selfSlot];
        self.spawnX = fx;
        self.spawnY = fy;
        self.spawnSet = true;
    }
    return true;
}
// Vehicle length from the model dimensions (the stop queue's
// own source, with its 4.6 m fallback): the unit of every
// queue step below.
float BackupModelLength(uint32_t model) {
    ProbeStopNatives();
    float len = 4.6f;
    if (g_p2n.modelDims) {
        Vector3 mn{}, mx{};
        MISC::GET_MODEL_DIMENSIONS(model, &mn, &mx);
        if (mx.y - mn.y > 1.0f) len = mx.y - mn.y;
    }
    return len;
}
// True when the point (x, y) is another live unit's assigned
// park point, or within a car length of its vehicle (2D,
// 5 m: the spawn claim's distance, #5). Only units that hold
// a park point can claim one — Enroute (assigned at spawn)
// and OnScene (parked on it); a Loading unit has none yet and
// a Leaving unit's point is stale history. The computing
// unit's own slot never claims against itself.
bool BackupParkPointClaimed(int32_t selfSlot, float x, float y) {
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (i == selfSlot) continue;
        const BackupUnit& o = g_bk.units[i];
        if (!o.used) continue;
        if (o.state != kBkEnroute && o.state != kBkOnScene)
            continue;
        const float pdx = x - o.parkX, pdy = y - o.parkY;
        if (pdx * pdx + pdy * pdy < 25.0f) return true;
        if (o.veh && ENTITY::DOES_ENTITY_EXIST(o.veh)) {
            const Vector3 vp = ENTITY::GET_ENTITY_COORDS(o.veh,
                                                          false);
            const float vdx = x - vp.x, vdy = y - vp.y;
            if (vdx * vdx + vdy * vdy < 25.0f) return true;
        }
    }
    return false;
}
// The occupancy test the park picks share (BACKUP MECHANICS
// #11): a registry claim (above), or any vehicle at all
// within 2.5 m of the point — the stop queue's own test and
// radius, which also keeps a park point off the scene's own
// cars. Callers probe first (ProbeStopNatives for nearVeh).
bool BackupParkOccupied(int32_t selfSlot, const Vector3& pt) {
    if (BackupParkPointClaimed(selfSlot, pt.x, pt.y)) return true;
    if (g_p2n.nearVeh &&
        VEHICLE::IS_ANY_VEHICLE_NEAR_POINT(pt, 2.5f))
        return true;
    return false;
}
// Park point for a ground slot: an offset in the anchor frame
// (behind + beside the officer), node-resolved when possible.
// BACKUP MECHANICS #11 (generic-slot occupancy): the resolved
// point now runs the stop queue's occupancy step-back — if
// something already holds it (another unit's assigned park
// point or vehicle, or any vehicle within 2.5 m), the unit
// steps one full slot further back along the anchor frame
// (its own length + 1.5 m, the queue's step), never sideways,
// and the stepped point is node-resolved and tested again;
// up to three step-backs, and the last candidate is accepted
// regardless — the generic path has no fallback left to
// refuse into, so a unit is never denied its park. An
// unoccupied first candidate resolves exactly as before.
void BackupParkPoint(const BackupUnit& u, int32_t slot, Vector3& out,
                     float& outH) {
    static const float kOff[4][2] = {
        {-7.0f, -9.0f}, {7.0f, -12.0f}, {-14.0f, -4.0f}, {14.0f, -6.0f}};
    const float ox = kOff[slot & 3][0];
    float oy = kOff[slot & 3][1];
    const float rad = u.ah * 0.017453292f;
    const float s = DoorSin(rad), c = DoorCos(rad);
    const float stepBack = BackupModelLength(u.vehModel) + 1.5f;
    ProbeBackupNatives();
    ProbeStopNatives();
    Vector3 pt = MakeVec(u.ax, u.ay, u.az);
    float ph = u.ah;
    for (int32_t step = 0; step < 4; ++step) {
        const float x = u.ax + s * oy + c * ox;
        const float y = u.ay + c * oy - s * ox;
        bool snapped = false;
        if (g_bkn.nodeHead) {
            Vector3 node;
            float h = 0;
            if (PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                    MakeVec(x, y, u.az), &node, &h, 1, 3.0f,
                    0.0f)) {
                pt = node;
                ph = h;
                snapped = true;
            }
        }
        if (!snapped) {
            float z = u.az;
            if (g_sn.groundZ) {
                float gz = 0;
                if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                        MakeVec(x, y, u.az + 40.0f), &gz, false,
                        false))
                    z = gz;
            }
            pt = MakeVec(x, y, z);
            ph = u.ah;
        }
        if (step == 3 || !BackupParkOccupied(slot, pt)) break;
        oy -= stepBack; // one slot further back, same line
    }
    out = pt;
    outH = ph;
}
// Stop-context park point: the queue behind the OFFICER'S
// vehicle, computed in its own frame. Slot 0 sits directly
// behind it with a 1.0 m LEFT lateral offset (the Code 2 spot);
// each further slot steps one car-length behind the previous
// along the same line; the park heading is the officer
// vehicle's heading (park parallel, same direction). Because
// "behind" and "left" resolve in the vehicle's frame, the
// queue stands on the officer's side of the road BY
// CONSTRUCTION — no computed point can land across the road
// (the generic BackupParkPoint alternates sides of the anchor
// and snaps to the nearest road node: the cross-road parking
// StarkillerVv reported). Spacing: half the officer length +
// half the unit length + 1.5 m puts slot 0's centre behind
// the officer's bumper — a 1.5 m bumper-to-bumper clearance,
// StarkillerVv's number (2026-10-19, tightened from the
// shipped 2.0 m) — then unit length + 1.5 m per further
// slot; lengths come from GET_MODEL_DIMENSIONS with the
// same 4.6 m fallbacks. A point something already occupies
// steps the unit one slot further back along the line —
// never sideways, never across. The point is the RAW offset
// point: no road-node snap anywhere on this path (the
// generic path's node snap is the mid-lane suspect class and
// never touches a stop unit's point or heading).
// Returns false when the officer vehicle is gone (the caller
// falls back to the generic park point).
bool BackupStopParkPoint(const BackupUnit& u, Vector3& out,
                         float& outH) {
    const Vehicle ov = g_stop.officerVeh;
    if (!ov || !ENTITY::DOES_ENTITY_EXIST(ov)) return false;
    ProbeStopNatives();
    float lenO = 4.6f, lenU = 4.6f;
    if (g_p2n.modelDims) {
        Vector3 mn{}, mx{};
        MISC::GET_MODEL_DIMENSIONS(
            uint32_t(ENTITY::GET_ENTITY_MODEL(ov)), &mn, &mx);
        if (mx.y - mn.y > 1.0f) lenO = mx.y - mn.y;
        MISC::GET_MODEL_DIMENSIONS(u.vehModel, &mn, &mx);
        if (mx.y - mn.y > 1.0f) lenU = mx.y - mn.y;
    }
    float dist = lenO * 0.5f + lenU * 0.5f + 1.5f +
                 float(u.stopSlot) * (lenU + 1.5f);
    const Vector3 op = ENTITY::GET_ENTITY_COORDS(ov, false);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(ov);
    const float rx = fw.y, ry = -fw.x; // right vector, 2D
    for (int32_t step = 0; step < 4; ++step) {
        // Offset frame: +x is the vehicle's right, +y its
        // forward — so the queue point is x = -1.0 (left),
        // y = -dist (behind). The fallback composes the same
        // point from the forward vector (StopAcquire's shape).
        const Vector3 pt =
            g_sn.offset
                ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                      ov, MakeVec(-1.0f, -dist, 0.0f))
                : MakeVec(op.x - fw.x * dist - rx * 1.0f,
                          op.y - fw.y * dist - ry * 1.0f, op.z);
        const bool occupied =
            step < 3 && g_p2n.nearVeh &&
            VEHICLE::IS_ANY_VEHICLE_NEAR_POINT(pt, 2.5f);
        if (!occupied) {
            out = pt;
            outH = ENTITY::GET_ENTITY_HEADING(ov);
            return true;
        }
        dist += lenU + 1.5f; // one slot further back, same line
    }
    return false;
}
// EMS-scene park point (BACKUP MECHANICS #11): defined with
// the EMS section below, where g_ems lives; called from
// BackupSpawnUnit's park pick. Returns false for any unit
// that is not an EMS-scene unit (the caller falls through to
// the generic park point).
bool BackupEmsParkPoint(const BackupUnit& u, int32_t slot,
                        Vector3& out, float& outH);

// --- Unit lifecycle --------------------------------------------------
void BackupFeedUnit(const BackupUnit& u, const char* what) {
    StrBuf msg;
    msg.Add("Backup: ");
    msg.Add(kBackupTypeNames[u.type]);
    msg.Add(" (");
    msg.Add(kAgencyShort[u.agency]);
    msg.Add(") ");
    msg.Add(what);
    Notify(msg.buf);
}
// Hand a unit's entities back to the game (the tree's release
// discipline: never hard-delete under the game) and free the slot.
void BackupFreeUnit(int32_t slot) {
    BackupUnit& u = g_bk.units[slot];
    if (!u.used) return;
    if (u.blip) StopRemoveBlip(u.blip);
    Ped crew[5] = {u.driver, u.pax, u.xcrew[0], u.xcrew[1], u.dog};
    for (int32_t i = 0; i < 5; ++i) {
        Ped p = crew[i];
        if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(p);
        if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(p, false);
        if (g_sn.blockEvents)
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, false);
        if (g_sn.pedDone) ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
    }
    if (u.veh && ENTITY::DOES_ENTITY_EXIST(u.veh) && g_sn.vehDone) {
        Vehicle v = u.veh;
        ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
    }
    if (u.vehModel) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(u.vehModel);
    if (u.pedModel) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(u.pedModel);
    // B5: the extra seats' models were each requested once at
    // request time (distinct models only); release each once.
    // crewModel[0] IS pedModel and crewModel[1] pairs below
    // only when it differs from every earlier seat's model.
    for (int32_t ord = 1; ord < 4; ++ord) {
        const uint32_t m = u.crewModel[ord];
        if (!m || m == u.pedModel) continue;
        bool dup = false;
        for (int32_t k = 1; k < ord; ++k)
            if (u.crewModel[k] == m) dup = true;
        if (!dup) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(m);
    }
    // The K9 dog model, requested per K9 request in
    // BackupRequestUnitImpl, pairs here (audit D-F07): every
    // K9 exit — staging timeout, dismissal release, crew down,
    // teardown — funnels through this free, so the dog model
    // is released exactly once per request. B-9: the model is
    // the division's own dog now (u.dogModel), shepherd where
    // the set names none.
    if (u.type == kBkK9 || u.dog)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
            u.dogModel ? u.dogModel : 0x431FC24Cu);
    // Batch 2 B-7: the coroner camera prop goes with the unit
    // (a crew wiped out mid-photo must not strand it).
    if (u.corCam) {
        Object o = u.corCam;
        u.corCam = 0;
        ProbeEmsNatives();
        if (g_emsn.deleteObj) ENTITY::DELETE_OBJECT(&o);
    }
    BackupLog("free", u.type, slot);
    u = BackupUnit();
}
// Region at an arbitrary point (the BackupPlayerRegion math
// over explicit coordinates — the roadblock engine anchors its
// units at the block spot, not at the officer).
int32_t BackupRegionAt(float x, float y, float z) {
    ProbeBackupNatives();
    if (!g_bkn.zoneName) return kBkRegCity;
    const char* zid = ZONE::GET_NAME_OF_ZONE(MakeVec(x, y, z));
    return BackupRegionForZone(zid);
}
// A request denial, named by its gate (StarkillerVv,
// 2026-10-19: the old generic "no officer available for that
// unit" didn't say WHICH condition refused). One feed line,
// "Backup: <Type> - <reason>"; every caller of the request
// path (menu rows, packages, auto-panic, the Dispatch
// suggestion send, pursuit joins, anchored EMS) hears the
// same lines, because the denial IS the request path's
// channel — no caller adds a line of its own. The one
// exception is the roadblock preference loop (D-F03): its
// per-type attempts are fallbacks inside ONE request, so
// they pass quietDeny and the deployment's aggregate line
// ("roadblock denied - no unit available" on total failure,
// nothing on success) speaks once for the whole request.
void BackupDenyFeed(int32_t type, const char* reason) {
    StrBuf msg;
    msg.Add("Backup: ");
    msg.Add(kBackupTypeNames[type]);
    msg.Add(" - ");
    msg.Add(reason);
    Notify(msg.buf);
}
// Request a unit. Returns the slot or -1 (cap / no vehicle
// source — the feed line says which). The anchor is the player's
// position + heading NOW; units respond to where the officer is.
// The roadblock variant (PURSUIT-PREP 2b) anchors at the block
// spot with a custom park point across the road: the unit is a
// registry unit in every respect (spawn node at the matrix
// distance from the ANCHOR, staged load, drive-in, dismiss) —
// only its destination differs.
int32_t BackupRequestUnitImpl(int32_t type, int32_t code,
                              bool pursuit, bool useAnchor,
                              float ax, float ay, float az,
                              float ah, bool roadblock, float px,
                              float py, float pz, float ph,
                              bool quietDeny) {
    Ped ped = 0;
    if (!PlayerReady(ped)) return -1;
    const int32_t slot = BackupFindSlot(g_bk.units, type);
    if (slot < 0) {
        if (!quietDeny)
            BackupDenyFeed(type, BackupIsAirType(type)
                                     ? "at capacity (1 air) - dismiss "
                                       "one first"
                                     : "at capacity (4 ground) - "
                                       "dismiss one first");
        return -1;
    }
    const int32_t region =
        useAnchor ? BackupRegionAt(ax, ay, az)
                  : BackupPlayerRegion(ped);
    // B-7: the highway override resolves at this same seam for
    // every request path — probed at the anchor point for an
    // anchored request, at the officer for a plain one.
    float anx = ax, any = ay, anz = az;
    if (!useAnchor) {
        Vector3 pp0 = ENTITY::GET_ENTITY_COORDS(ped, true);
        anx = pp0.x;
        any = pp0.y;
        anz = pp0.z;
    }
    const bool highway =
        type == kBkStatePatrol && BackupPointOnHighway(anx, any, anz);
    const int32_t agency = BackupResolveAgency(type, region, highway);
    const int32_t roll = CalloutRand(0, 100000);
    uint32_t vehModel = 0;
    int32_t paxChance = 0;
    if (!BackupPickVehicle(type, region, agency, roll, vehModel,
                            paxChance)) {
        // Staffing: the type's division pool for this region,
        // intersected with the resolved agency's fleet, AND
        // the agency fallback both came up empty.
        if (!quietDeny)
            BackupDenyFeed(type, "no vehicle staffed in this region");
        return -1;
    }
    // B5 (X-12): one loadout entry binds the unit (B-3), the
    // crew size rolls from its NumPeds (B-2), and every seat
    // picks its own officer from it (B-1).
    const int32_t loadoutIdx = BackupPickLoadout(agency, vehModel);
    int32_t crewN;
    if (type == kBkK9) {
        // PR's K9 divisions are handler-solo: the picked
        // vehicle's pax_chance (0 in every PR K9 set) keeps
        // its shipped say.
        crewN = (paxChance > 0 && CalloutRand(0, 100) < paxChance)
                    ? 2
                    : 1;
    } else if (type == kBkBike) {
        crewN = 1; // a bike has no second seat (PC Motor 1-1)
    } else if (loadoutIdx >= 0) {
        crewN = BackupCrewSizeRoll(agency, loadoutIdx,
                                   CalloutRand(0, 100000));
    } else {
        crewN = (!BackupIsAirType(type) && paxChance > 0 &&
                 CalloutRand(0, 100) < paxChance)
                    ? 2
                    : 1;
    }
    uint32_t crewModel[4] = {};
    int32_t crewInv[4] = {};
    for (int32_t ord = 0; ord < crewN; ++ord) {
        if (!BackupPickCrewSeat(type, region, agency, loadoutIdx,
                                CalloutRand(0, 100000),
                                crewModel[ord], crewInv[ord])) {
            if (ord == 0) {
                // Staffing: the officer pool intersection AND
                // the loadout-0 fallback scan (freemode pair
                // excluded) both came up empty.
                if (!quietDeny)
                    BackupDenyFeed(
                        type, "no officer staffed in this region");
                return -1;
            }
            crewN = ord; // a later seat truncates; the unit answers
            break;
        }
    }
    const uint32_t pedModel = crewModel[0];
    BackupUnit& u = g_bk.units[slot];
    u = BackupUnit();
    u.used = true;
    u.type = type;
    u.code = code;
    u.state = kBkLoading;
    u.agency = agency;
    u.region = region;
    u.vehModel = vehModel;
    u.pedModel = pedModel;
    // B5: the crew as picked above rides the unit record.
    u.crewN = crewN;
    u.loadoutIdx = loadoutIdx;
    for (int32_t ord = 0; ord < 4; ++ord) {
        u.crewModel[ord] = crewModel[ord];
        u.crewInv[ord] = crewInv[ord];
    }
    if (type == kBkK9) {
        // B-9: the division's own dog (PR k9_model); the
        // shepherd is the documented default where a set
        // names none.
        const uint32_t dm = kBackupDivs[type][region].dogModel;
        u.dogModel = dm ? dm : 0x431FC24Cu;
    }
    u.pursuit = pursuit;
    u.roadblock = roadblock;
    if (roadblock) {
        u.customPark = true;
        u.cpX = px;
        u.cpY = py;
        u.cpZ = pz;
        u.cpH = ph;
    }
    // Stop context (2026-10-19): a ground police unit called to
    // the officer while a traffic stop is live belongs to that
    // stop — it parks in the stop queue behind the officer's
    // vehicle (BackupStopParkPoint) and is dismissed when the
    // stop ends (BackupOnStopEnd). The stamp covers EVERY
    // Assist arrival at the stop, all unit types ("like every
    // assist", StarkillerVv 2026-10-19): the Assist page's
    // Patrol / State / K9, Tactical's SWAT rows, the Panic /
    // Group packages' patrol cars, auto-panic and the Dispatch
    // suggestion all ride this one unanchored path, and the
    // stamp no longer waits for the Stopped phase — a unit
    // requested while the stop is still pulling over is staged
    // (models stream, THEN BackupSpawnUnit reads the officer
    // vehicle's live position), so by spawn the stop has
    // settled and the queue point resolves against it; a stop
    // that ends first dismisses the unit by stamp whatever
    // state it reached, exactly as a Stopped-phase request
    // could already be dismissed mid-load. Anchored requests
    // answer to their own anchors (scenes, EMS incidents),
    // roadblocks to the pursuit's engine, pursuit-flagged
    // hunters hunt, and air + services never park at a stop.
    // The queue index counts the stop's live units ahead of
    // this one; a mid-stop dismissal can reissue an index, and
    // the park point's occupancy step-back separates the pair
    // again.
    if (!useAnchor && !roadblock && !pursuit &&
        !BackupIsAirType(type) && !BackupIsServiceType(type) &&
        StopActive()) {
        u.stopCtx = true;
        u.stopStamp = g_stop.startedAt;
        int32_t q = 0;
        for (int32_t i = 0; i < kBkGroundCap; ++i) {
            const BackupUnit& o = g_bk.units[i];
            if (o.used && o.stopCtx && o.stopStamp == u.stopStamp &&
                o.state != kBkLeaving)
                ++q;
        }
        u.stopSlot = q;
    }
    // Pax: B5 derives the second officer from the crew pick
    // itself — wantPax now simply records that the unit fields
    // more than its driver.
    u.wantPax = crewN > 1;
    if (useAnchor) {
        u.ax = ax;
        u.ay = ay;
        u.az = az;
        u.ah = ah;
    } else {
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
        u.ax = pp.x;
        u.ay = pp.y;
        u.az = pp.z;
        u.ah = ENTITY::GET_ENTITY_HEADING(ped);
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    u.stageAt = now;
    u.deadline = now + 6000;
    STREAMING::REQUEST_MODEL(vehModel);
    STREAMING::REQUEST_MODEL(pedModel);
    // B5: each DISTINCT extra-seat model is requested once;
    // BackupFreeUnit releases in the same pairing.
    for (int32_t ord = 1; ord < crewN; ++ord) {
        const uint32_t m = crewModel[ord];
        bool dup = (m == pedModel);
        for (int32_t k = 1; k < ord && !dup; ++k)
            if (crewModel[k] == m) dup = true;
        if (!dup) STREAMING::REQUEST_MODEL(m);
    }
    if (type == kBkK9)
        STREAMING::REQUEST_MODEL(u.dogModel ? u.dogModel
                                            : 0x431FC24Cu);
    StrBuf msg;
    msg.Add("Backup: ");
    msg.Add(kBackupTypeNames[type]);
    msg.Add(" (");
    msg.Add(kAgencyShort[agency]);
    msg.Add(") responding");
    if (code == 3) msg.Add(" Code 3");
    else if (code == 2) msg.Add(" Code 2");
    Notify(msg.buf);
    BackupLog("request", type, code);
    return slot;
}
int32_t BackupRequestUnit(int32_t type, int32_t code, bool pursuit) {
    return BackupRequestUnitImpl(type, code, pursuit, false, 0, 0,
                                  0, 0, false, 0, 0, 0, 0, false);
}
// The roadblock deployment request (PURSUIT-PREP 2b): a Code 3
// registry unit anchored at the block spot (ax..ah = the spot's
// position + the road's heading there), parking at the custom
// point (px..ph) across the road. Not pursuit-flagged: the
// enroute supervisor's hunt branch owns pursuit-flagged units,
// and this unit's whole job is to reach its park point and set
// up — the pursuit's deployment record tracks it by slot. Its
// sole caller is PursuitDeployStart's preference loop, so it
// passes quietDeny (D-F03): a failed fallback type posts no
// named denial; the deployment's aggregate outcome speaks
// once.
int32_t BackupRequestRoadblockUnit(int32_t type, float ax,
                                   float ay, float az, float ah,
                                   float px, float py, float pz,
                                   float ph) {
    return BackupRequestUnitImpl(type, 3, false, true, ax, ay, az,
                                 ah, true, px, py, pz, ph, true);
}
// Anchored request (Better EMS): a plain registry unit whose
// anchor is an explicit scene point, not the officer — the
// staged load, spawn node (matrix distance from the ANCHOR),
// drive-in, park point and dismiss are the shared pipeline in
// every respect; only the destination differs.
int32_t BackupRequestUnitAt(int32_t type, int32_t code, float ax,
                            float ay, float az, float ah) {
    return BackupRequestUnitImpl(type, code, false, true, ax, ay,
                                 az, ah, false, 0, 0, 0, 0, false);
}
// BACKUP MECHANICS #9 lead point: the suspect vehicle's
// position projected along its current course by the distance
// it covers while the intercepting unit closes the present gap
// head-on — the tree's approximation of PC's time-based
// intercept (LSPDFR-CHASE:7902, :7962: the in-front unit's
// drive speed is derived from timeToUs = gap / suspectSpeed,
// so unit and suspect arrive together; no fixed lead distance
// exists in the PC source to copy). The closing speed is the
// hunt's own 32 m/s plus the suspect's speed (the head-on
// sum), so a stationary suspect projects onto his own
// position and the lead grows with his speed. Course = the
// suspect vehicle's heading, in this file's sin/cos
// convention (see BackupFindSpawnNode's bearing math).
Vector3 BackupPursuitLeadPoint(const Vector3& tp, float suspectH,
                               float suspectSpeed,
                               const Vector3& vp) {
    const float dx = tp.x - vp.x, dy = tp.y - vp.y;
    const float gap = DoorSqrt(dx * dx + dy * dy);
    const float close = 32.0f + suspectSpeed;
    const float t = close > 0.0f ? gap / close : 0.0f;
    const float lead = suspectSpeed * t;
    const float rad = suspectH * 0.017453292f;
    return MakeVec(tp.x + DoorSin(rad) * lead,
                   tp.y + DoorCos(rad) * lead, tp.z);
}
// A backup unit's blip face by type (blip variety, 2026-11-14 —
// docs/BLIP-VARIETY-PROPOSAL.md Part C, with StarkillerVv's
// amendments: police-car rows wear 42, helicopter rows 15).
// The type is in the icon where the catalogue carries one;
// the blue family marks law enforcement, services wear their
// own. No dog sprite exists — K9 wears the handler's
// officer-on-foot icon. An out-of-range type keeps the shipped
// face (dot, blue).
void BackupUnitBlipFace(int32_t type, int32_t& sprite,
                        int32_t& colour) {
    switch (type) {
        case kBkLocalPatrol: sprite = 42;  colour = 3;  break; // POLICE_CHASE
        case kBkStatePatrol: sprite = 42;  colour = 53; break; // colour split
        case kBkLocalSWAT:   sprite = 128; colour = 3;  break; // GANG_COPS
        case kBkNooseSWAT:   sprite = 235; colour = 54; break; // SHIELD_COPS
        case kBkK9:          sprite = 56;  colour = 3;  break; // COP_PATROL
        case kBkBike:        sprite = 42;  colour = 3;  break; // shares Patrol
        case kBkLocalAir:    sprite = 15;  colour = 3;  break; // POLICE_HELI_SPIN
        case kBkNooseAir:    sprite = 422; colour = 54; break; // PLAYER_HELI
        case kBkAmbulance:   sprite = 61;  colour = 4;  break; // HOSPITAL
        case kBkFiretruck:   sprite = 39;  colour = 51; break; // FIRE
        case kBkCoroner:     sprite = 274; colour = 55; break; // DEAD
        default:             sprite = 1;   colour = 3;  break;
    }
}

// Create the unit's entities and set it rolling (called when the
// staged models land).
void BackupSpawnUnit(int32_t slot) {
    BackupUnit& u = g_bk.units[slot];
    Ped officer = 0;
    if (!PlayerReady(officer)) { BackupFreeUnit(slot); return; }
    const BackupDivDef& div = kBackupDivs[u.type][u.region];
    Vector3 spawn;
    float spawnH = 0;
    const bool air = BackupIsAirType(u.type);
    if (air) {
        // Air units spawn high + out, then fly the mission in.
        const float ang = (u.ah + 180.0f) * 0.017453292f;
        spawn = MakeVec(u.ax + DoorSin(ang) * 300.0f,
                        u.ay + DoorCos(ang) * 300.0f, u.az + 120.0f);
        spawnH = u.ah;
    } else {
        // BACKUP MECHANICS #6 (progressive spawn distance:
        // PC's accumulator, LSPDFR-BM:4043, approximated):
        // +50 m per other active ground unit over the table
        // value, capped at 300 m. The count is read live at
        // the pick, so the distance relaxes as units dismiss
        // (no accumulator state). The grown distance feeds
        // both the node search and the raw-point fallback
        // inside BackupFindSpawnNode, and composes with #5's
        // rotated bearings / absolute 5 m claim test
        // unchanged.
        float spawnDist = float(div.spawnDist) +
            50.0f * float(BackupActiveGroundUnitCount(slot));
        if (spawnDist > 300.0f) spawnDist = 300.0f;
        // BACKUP MECHANICS #9 (intercept-ahead pursuit joins:
        // PC's 85%-front mechanic, LSPDFR-BM:4354-4482). A
        // pursuit response takes a different spawn in PC: the
        // point is computed from the SUSPECT — his position
        // and course — with two independent rolls made once
        // per spawn computation in LSPDFR's pursuit spawn
        // function (literals verified in the decompiled
        // manager): spawnInFront = 85%, goAgainstTraffic =
        // 10%. In front, the unit materialises ahead of the
        // suspect's travel direction and meets the chase
        // head-on; against traffic flips the computed spawn
        // heading by +180° at the same position (the manager's
        // own branch), so the unit faces back against the
        // flow. Only a pursuit spawn that yields Zero falls
        // back to the old ground system (LSPDFR-BM:2676).
        // Here the same pick machinery (BackupFindSpawnNode)
        // is re-anchored on the seam's suspect vehicle — the
        // shared primary in the multi-suspect model — so
        // #5's bearing rotation and node claims, #6's grown
        // distance (now measured from the suspect) and #8's
        // occlusion guard all compose unchanged; the guard is
        // camera-based, anchor-independent, and is exactly
        // what keeps an ahead spawn from popping in in front
        // of the suspect in plain sight. Pointing the
        // behind-first bearing table ahead is an anchor
        // heading flip: bearing 180 against (suspect heading
        // + 180) resolves straight ahead of the suspect, and
        // the fan widens around his front. The not-in-front
        // outcome (15%) uses the plain table against the
        // suspect's heading — behind the suspect, still
        // suspect-relative, NOT the old player anchor: PC's
        // computation is suspect-relative in both outcomes
        // and only the Zero result falls back. The fallback
        // analogue here: the seam is dead, or the suspect
        // vehicle is gone, at spawn time — the pick is then
        // today's player-anchored pick byte-for-byte.
        // Roadblock units never reach this branch (they are
        // not pursuit-flagged by construction), air keeps its
        // own fixed spawn (PC's pursuit spawn is a ground
        // path computation; air is a separate system on both
        // sides), and the rolls are per spawn, so an auto-join
        // and a Pursuit-page request roll identically.
        const bool seamLive = u.pursuit && g_bk.pursuitActive &&
            g_bk.pursuitVeh &&
            ENTITY::DOES_ENTITY_EXIST(g_bk.pursuitVeh);
        if (seamLive) {
            Vector3 sp = ENTITY::GET_ENTITY_COORDS(
                g_bk.pursuitVeh, true);
            const float sh =
                ENTITY::GET_ENTITY_HEADING(g_bk.pursuitVeh);
            const bool front = CalloutRand(0, 100) < 85;
            const bool against = CalloutRand(0, 100) < 10;
            BackupFindSpawnNode(sp.x, sp.y, sp.z,
                                front ? sh + 180.0f : sh,
                                spawnDist, spawn, spawnH, slot);
            u.intercept = front;
            if (against) {
                spawnH += 180.0f;
                if (spawnH >= 360.0f) spawnH -= 360.0f;
            }
        } else {
            BackupFindSpawnNode(u.ax, u.ay, u.az, u.ah, spawnDist,
                                spawn, spawnH, slot);
        }
    }
    Vehicle veh = VEHICLE::CREATE_VEHICLE(u.vehModel, spawn, spawnH,
                                          false, false, false);
    if (!veh) {
        // The request was accepted but the game refused the
        // spawn — same stood-down line as the staged-load
        // timeout, so the officer hears why the unit vanished.
        BackupFeedUnit(u, "unavailable - unit stood down");
        BackupFreeUnit(slot);
        return;
    }
    u.veh = veh;
    ENTITY::SET_ENTITY_HEADING(veh, spawnH);
    if (g_p2n.mission) ENTITY::SET_ENTITY_AS_MISSION_ENTITY(veh, true,
                                                            true);
    VEHICLE::SET_VEHICLE_ENGINE_ON(veh, true, true, false);
    // Crew type by role: officers COP, medics MEDIC, fire FIRE.
    int32_t pedType = 6; // PEDTYPE_COP
    if (u.type == kBkAmbulance || u.type == kBkCoroner) pedType = 20;
    if (u.type == kBkFiretruck) pedType = 21;
    // B5: the crew spawns per seat from the per-seat pick —
    // each officer his own model and his own entry's
    // inventory. The count caps at the vehicle's real seats
    // (driver + GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS; the
    // probe failing keeps the pre-B5 cap of 2).
    ProbeBackupNatives();
    int32_t seats = 2;
    if (g_bkn.maxPax)
        seats = VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh) +
                1;
    int32_t nCrew = u.crewN;
    if (nCrew < 1) nCrew = 1;
    if (nCrew > 4) nCrew = 4;
    if (nCrew > seats) nCrew = seats;
    for (int32_t ord = 0; ord < nCrew; ++ord) {
        const uint32_t model =
            u.crewModel[ord] ? u.crewModel[ord] : u.pedModel;
        Ped o = PED::CREATE_PED_INSIDE_VEHICLE(veh, pedType, model,
                                               ord - 1, false,
                                               false);
        if (!o) {
            if (ord == 0) {
                BackupFeedUnit(u, "unavailable - unit stood down");
                BackupFreeUnit(slot);
                return;
            }
            break; // a later seat refused: the unit still answers
        }
        BackupUnitSetOfficer(u, ord, o);
        if (g_p2n.mission)
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(o, true, true);
        // Vanilla dress (2026-10-19): pin the model's default
        // uniform deterministically instead of engine spawn
        // dress — applied per officer, independently (B-1).
        PED::SET_PED_DEFAULT_COMPONENT_VARIATION(o);
        BackupArmOfficer(o, u.agency, u.crewInv[ord]);
    }
    if (g_sn.blipAdd) {
        u.blip = HUD::ADD_BLIP_FOR_ENTITY(veh);
        if (u.blip) BlipGraveyardForget(u.blip);
        if (u.blip) {
            int32_t sprite = 1, colour = 3;
            BackupUnitBlipFace(u.type, sprite, colour);
            BlipSetSprite(u.blip, sprite);
            if (g_sn.blipColour)
                HUD::SET_BLIP_COLOUR(u.blip, colour);
        }
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    u.stageAt = now;
    if (air) {
        u.state = kBkAirborne;
        ProbeBackupNatives();
        if (g_bkn.heliMission) {
            // MISSION_CIRCLE (9) over the anchor; targetReachedDist
            // doubles as the hover distance for CIRCLE.
            TASK::TASK_HELI_MISSION(u.driver, veh, 0, 0,
                                    MakeVec(u.ax, u.ay, u.az), 9,
                                    40.0f, 55.0f, u.ah, 45, 30, -1.0f,
                                    0);
        }
        BackupFeedUnit(u, "airborne and orbiting");
        return;
    }
    // Ground: park point from the anchor frame, then drive in.
    // A roadblock unit parks at its custom point instead — the
    // block spot across the road (PURSUIT-PREP 2b).
    Vector3 park;
    float parkH = 0;
    if (u.customPark) {
        park = MakeVec(u.cpX, u.cpY, u.cpZ);
        parkH = u.cpH;
    } else if (u.stopCtx && BackupStopParkPoint(u, park, parkH)) {
        // The stop queue behind the officer's vehicle.
    } else if (BackupEmsParkPoint(u, slot, park, parkH)) {
        // BACKUP MECHANICS #11: an EMS-scene unit queues
        // behind its incident anchor instead of taking a
        // generic slot.
    } else {
        BackupParkPoint(u, slot, park, parkH);
    }
    u.parkX = park.x;
    u.parkY = park.y;
    u.parkZ = park.z;
    u.parkH = parkH;
    u.state = kBkEnroute;
    u.deadline = now + 90000;
    if (u.code == 3 && g_p2n.setSiren) {
        VEHICLE::SET_VEHICLE_SIREN(veh, true);
        if (g_p2n.muteSirens)
            VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(veh, false);
        u.sirenOn = true;
    } else if (u.code == 2 && g_p2n.setSiren && g_p2n.muteSirens) {
        // BACKUP MECHANICS #12: Code 2 runs lights on, sound
        // off — the Ultimate Backup model (UB-INI:55) — instead
        // of fully dark: the siren engages, then the script
        // mute (SET_VEHICLE_HAS_MUTED_SIRENS =
        // bSirenMutedByScript, the same pin the player's DLS
        // mute drives) holds the sound. Gated on BOTH probes:
        // without the mute pin an engaged Code 2 would SOUND,
        // the opposite of the model, so a mute-probe failure
        // leaves the unit dark (the pre-#12 behaviour) rather
        // than loud. u.sirenOn carries the state, so the
        // deploy (park) and dismiss siren-off legs cover this
        // unit exactly as they cover a Code 3 unit.
        VEHICLE::SET_VEHICLE_SIREN(veh, true);
        VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(veh, true);
        u.sirenOn = true;
    }
    if (u.intercept && g_bk.pursuitActive && g_bk.pursuitVeh &&
        ENTITY::DOES_ENTITY_EXIST(g_bk.pursuitVeh) &&
        g_sn.driveToCoord) {
        // BACKUP MECHANICS #9: an intercept unit's first drive
        // is the intercept course itself — the lead point at
        // hunt speed, the supervision hunt's own call shape —
        // not the park drive. The park point sits in the
        // player anchor's frame behind the chase, and the
        // supervision's 2 s re-task throttle would otherwise
        // spend the unit's first seconds driving back through
        // it. stageAt was stamped above, so the supervision
        // cadence continues from this issue seamlessly.
        Vector3 tp = ENTITY::GET_ENTITY_COORDS(g_bk.pursuitVeh,
                                                true);
        Vector3 lead = BackupPursuitLeadPoint(
            tp, ENTITY::GET_ENTITY_HEADING(g_bk.pursuitVeh),
            ENTITY::GET_ENTITY_SPEED(g_bk.pursuitVeh), spawn);
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(u.driver, veh, lead, 32.0f,
                                          0, int32_t(u.vehModel),
                                          786468, 8.0f, 1.0f);
    } else if (g_sn.driveToCoord) {
        const float speed = u.code == 3   ? 30.0f
                            : u.code == 2 ? 20.0f
                                          : 13.0f;
        const int32_t mode = u.code == 3 ? 786468 : 786603;
        // A stop unit drives to a 1.0 m TargetRadius (dev_ng
        // commands_task.sch:1870): the generic 6.0 m radius
        // lets the drive task consider itself arrived six
        // metres out — in its approach lane, short of the
        // queue point — which is how a stop unit settled
        // mid-lane in StarkillerVv's photo. The supervision
        // arrival radius + stall creep below match the tight
        // radius; non-stop arrivals keep 6.0 m byte-for-byte.
        const float radius = u.stopCtx ? 1.0f : 6.0f;
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(u.driver, veh, park, speed, 0,
                                          int32_t(u.vehModel), mode,
                                          radius, 1.0f);
    }
}
// Crew out, dog out (K9), guard positions taken: the unit is on
// scene. Guard points sit between the parked car and the anchor,
// spread by slot, facing the anchor (TASK_GUARD_CURRENT_POSITION
// with a defensive area — the engine's own assist behaviour:
// officers in the COP relationship group hold the area and
// answer threats; this section adds only the targeted rules in
// BackupOfficerAssist).
void BackupDeployUnit(int32_t slot) {
    BackupUnit& u = g_bk.units[slot];
    u.state = kBkOnScene;
    u.deployed = true;
    u.stageAt = MISC::GET_GAME_TIMER();
    if (u.sirenOn && g_p2n.setSiren) {
        VEHICLE::SET_VEHICLE_SIREN(u.veh, false);
        u.sirenOn = false;
    }
    if (u.roadblock && u.veh &&
        ENTITY::DOES_ENTITY_EXIST(u.veh)) {
        // The setup act (PURSUIT-PREP 2b): the unit DRIVES to
        // the spot like every registry unit — no teleporting —
        // and on arrival the crew squares the car across the
        // road and kills the engine, the v1 block's parked
        // posture, before stepping out.
        ENTITY::SET_ENTITY_HEADING(u.veh, u.cpH);
        VEHICLE::SET_VEHICLE_ENGINE_ON(u.veh, false, true, false);
    }
    if (u.stopCtx && u.veh && ENTITY::DOES_ENTITY_EXIST(u.veh)) {
        // Final heading for the stop queue: the drive task
        // carries no heading term, so a unit that settled AT
        // its queue point is squared to the officer vehicle's
        // heading (park parallel, same direction) — the
        // roadblock square above, gated on actually being at
        // the point; a deadline settle far off-point keeps the
        // lie it stopped in.
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
        const float dx = u.parkX - vp.x, dy = u.parkY - vp.y;
        if (dx * dx + dy * dy < 3.0f * 3.0f)
            ENTITY::SET_ENTITY_HEADING(u.veh, u.parkH);
    }
    for (int32_t ord = 0; ord < 4; ++ord) {
        Ped p = BackupUnitOfficer(u, ord);
        if (!p) continue;
        if (g_sn.leaveVeh) TASK::TASK_LEAVE_VEHICLE(p, u.veh, 0);
    }
    // The K9 dog rides in the back and comes out with the crew.
    if (u.type == kBkK9 && !u.dog) {
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
        // B-9: the division's own dog model, not a fixed breed.
        Ped dog = PED::CREATE_PED(28,
                                  u.dogModel ? u.dogModel
                                             : 0x431FC24Cu,
                                  vp, u.parkH, false, false);
        if (dog) {
            u.dog = dog;
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(dog, true, true);
            PED::SET_PED_RELATIONSHIP_GROUP_HASH(
                dog, int32_t(kRelGroupCop));
            if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(dog, true);
        }
    }
    // Guard point: halfway from the parked car to the anchor,
    // stepped sideways by slot so units don't stack.
    {
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
        float gx = (vp.x + u.ax) * 0.5f;
        float gy = (vp.y + u.ay) * 0.5f;
        const float dx = u.ax - vp.x, dy = u.ay - vp.y;
        const float len = DoorSqrt(dx * dx + dy * dy);
        if (len > 0.5f) {
            const float side = (slot % 2 == 0) ? 3.0f : -3.0f;
            gx += (-dy / len) * side;
            gy += (dx / len) * side;
        }
        float gz = u.az;
        if (g_sn.groundZ) {
            float g2 = 0;
            if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                    MakeVec(gx, gy, u.az + 40.0f), &g2, false, false))
                gz = g2;
        }
        u.guardX = gx;
        u.guardY = gy;
        u.guardZ = gz;
    }
    BackupFeedUnit(u, "on scene");
    // Services go to work (their workStage runs in supervision):
    // the crew's work point is the callout body when one exists,
    // else the anchor; it rides in the guard point fields.
    // EMS-incident units (u.ems) skip this entirely: the Better
    // EMS machine owns their crews.
    if (BackupIsServiceType(u.type) && !u.ems) {
        Ped body = EmsCoronerBodyPed();
        const bool hasBody = body && ENTITY::DOES_ENTITY_EXIST(body);
        if (hasBody) {
            Vector3 bp = ENTITY::GET_ENTITY_COORDS(body, true);
            u.guardX = bp.x;
            u.guardY = bp.y;
            u.guardZ = bp.z;
        }
        u.workStage = hasBody ? 1 : 3; // 3 = working, no body
        u.workAt = MISC::GET_GAME_TIMER() +
                   (u.type == kBkAmbulance   ? 15000
                    : u.type == kBkFiretruck ? 20000
                                             : 20000);
        if (!hasBody && u.type == kBkCoroner) u.workAt =
            MISC::GET_GAME_TIMER() + 6000; // a look, then clears
    }
}
// Send a unit home: crew back in, drive off, release at range.
// Batch 2 (BF5, B-23): the pursuit-end revert's tactic
// restore moves here, the dismiss funnel — a dismissed
// unit's driver never keeps a pursuit tactic profile into
// ambient life (the profile was latched by
// BackupTacticApply during the hunt). Defined below with
// the tactic machinery.
void BackupTacticRestore(BackupUnit& u);
void BackupDismissUnit(int32_t slot, bool announce) {
    BackupUnit& u = g_bk.units[slot];
    if (!u.used || u.state == kBkLeaving) return;
    BackupTacticRestore(u);
    if (u.sirenOn && g_p2n.setSiren && u.veh) {
        VEHICLE::SET_VEHICLE_SIREN(u.veh, false);
        u.sirenOn = false;
    }
    if (announce) BackupFeedUnit(u, "dismissed");
    BackupLog("dismiss", u.type, slot);
    if (BackupIsAirType(u.type)) {
        // Fly out: a GOTO mission 600 m up-range, release at range.
        ProbeBackupNatives();
        if (g_bkn.heliMission && u.driver && u.veh) {
            Vector3 pp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
            TASK::TASK_HELI_MISSION(u.driver, u.veh, 0, 0,
                                    MakeVec(pp.x + 600.0f, pp.y,
                                            pp.z + 80.0f),
                                    4, 60.0f, 30.0f, 0.0f, 80, 40,
                                    -1.0f, 0);
        }
        u.state = kBkLeaving;
        u.stageAt = MISC::GET_GAME_TIMER();
        return;
    }
    if (u.dog) {
        // The dog goes back in the car with his officer (he is
        // released with the crew if the warp misses).
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(u.dog);
    }
    u.state = kBkLeaving;
    u.stageAt = MISC::GET_GAME_TIMER();
    u.workStage = 0; // stage 0: crew boarding (supervision drives)
}
// --- Stop context: dismissal + pursuit transfer -----------------
// Dismiss every unit belonging to the stop stamped `stamp`
// through the registry's normal exit (BackupDismissUnit: crew
// boards, drives off, releases at range). The dismiss-all
// survival property is untouched — tow and transport are not
// registry units, so nothing here can sweep them.
void BackupDismissStopUnits(int32_t stamp) {
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        BackupUnit& u = g_bk.units[i];
        if (u.used && u.stopCtx && u.stopStamp == stamp) {
            u.stopCtx = false;
            BackupDismissUnit(i, false);
            BackupLog("stopdismiss", u.type, i);
        }
    }
}
// The stop ended — StopEnd's funnel calls this exactly once per
// stop, before the stop struct is zeroed. Every end dismisses
// the stop's units on the spot EXCEPT a fled end: the
// flee-by-car path calls PursuitStartFromStop immediately
// after StopEnd, and whether the pursuit adopts the units or
// they stand down is the transfer's verdict — so a fled end
// defers (BackupStopTransferToPursuit claims them, or the
// supervision sweep in BackupTick dismisses them 2 s on: the
// flee-on-foot case, or a busy pursuit that refused the latch).
void BackupOnStopEnd(int32_t why) {
    const int32_t stamp = g_stop.startedAt;
    bool any = false;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (u.used && u.stopCtx && u.stopStamp == stamp)
            any = true;
    }
    if (!any) return;
    if (why == kStopFled) {
        g_bk.stopEndPendingAt = MISC::GET_GAME_TIMER();
        g_bk.stopEndStamp = stamp;
        return;
    }
    BackupDismissStopUnits(stamp);
}
// Batch 2 (BF2, B-5): the felony stop's own flag, read-only
// outside this file — the stop's occupant handling stands
// down while the felony stop owns the occupants, and the
// seized-vehicle wander never arms under it.
bool BackupFelonyActive() { return g_bk.felonyActive; }
// The stop escalated into a pursuit (PursuitStartFromStop,
// after the latch took): the stop's units are NOT dismissed —
// their context transfers to the pursuit through the seam's own
// flag. Enroute units hunt from the next supervision beat; on
// PursuitFinish they are dismissed exactly like every seam
// unit (Batch 2, BF5 B-23), and the pursuit's caps treat them
// as its own.
void BackupStopTransferToPursuit() {
    if (!g_bk.stopEndPendingAt) return;
    const int32_t stamp = g_bk.stopEndStamp;
    g_bk.stopEndPendingAt = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        BackupUnit& u = g_bk.units[i];
        if (u.used && u.stopCtx && u.stopStamp == stamp) {
            u.stopCtx = false;
            u.pursuit = true;
            BackupLog("stoptransfer", u.type, i);
        }
    }
}
// Everything down, now: off-duty / death / boot hygiene.
void BackupTeardownAll() {
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        if (g_bk.units[i].used) BackupFreeUnit(i);
    // A teardown mid-load abandons the partner's in-flight
    // request: release its model (audit J-05a). Past stage 1
    // the model was already released at the spawn.
    if (g_bk.partnerStage == 1)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_bk.partnerModel);
    StopRemoveBlip(g_bk.partnerBlip); // blip variety: his mark
                                      // never outlives the teardown
    g_bk.partnerOn = false;
    g_bk.partnerStage = 0;
    if (g_bk.partnerPed &&
        ENTITY::DOES_ENTITY_EXIST(g_bk.partnerPed)) {
        Ped p = g_bk.partnerPed;
        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(p);
        if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(p, false);
        if (g_sn.pedDone) ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
    }
    g_bk.partnerPed = 0;
    g_bk.partnerVeh = 0;
    g_bk.felonyActive = false;
    g_bk.felonyStage = 0;
    g_bk.k9Busy = false;
    g_bk.k9ArrestPending = false;
    g_bk.suggLive = false;
    g_bk.pursuitActive = false;
    g_bk.pursuitPed = 0;
    g_bk.pursuitVeh = 0;
    EmsTeardown(); // Better EMS: patients + zone + suggestion
}

// --- Targeted assist (the rules this section adds on top of the
// guard task's engine behaviour) -------------------------------------
void BackupOfficerAssist(Ped officer, Ped playerPed,
                         int32_t now) {
    if (!officer || !ENTITY::DOES_ENTITY_EXIST(officer) ||
        ENTITY::IS_ENTITY_DEAD(officer, false))
        return;
    ProbeBackupNatives();
    // Already fighting: the engine + defensive guard area own it.
    if (g_bkn.inCombat && PED::IS_PED_IN_COMBAT(officer, 0)) return;
    // (a) A callout scene ped in combat with the player: engage.
    if (g_bkn.inCombat && g_con.combat) {
        for (int32_t r = 1; r <= 7; ++r) {
            Ped sp = CalloutRolePed(r);
            if (!sp || sp == officer ||
                !ENTITY::DOES_ENTITY_EXIST(sp) ||
                ENTITY::IS_ENTITY_DEAD(sp, false))
                continue;
            if (PED::IS_PED_IN_COMBAT(sp, playerPed)) {
                TASK::TASK_COMBAT_PED(officer, sp, 0, 16);
                return;
            }
        }
    }
    // (b) An escaping custody ped nearby: run him down on foot
    // (the arrest itself stays the player's / Custody's job).
    if (g_cun.fleeing) {
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        for (int32_t i = 0; i < kCustodyCap; ++i) {
            Ped cp = g_custody[i].ped;
            if (g_custody[i].state == kCustFree || !cp ||
                !ENTITY::DOES_ENTITY_EXIST(cp))
                continue;
            if (!PED::IS_PED_FLEEING(cp)) continue;
            Vector3 cp2 = ENTITY::GET_ENTITY_COORDS(cp, true);
            const float dx = cp2.x - op.x, dy = cp2.y - op.y;
            if (dx * dx + dy * dy < 25.0f * 25.0f) {
                if (g_cun.goToEnt)
                    TASK::TASK_GO_TO_ENTITY(officer, cp, -1, 1.2f,
                                            2.0f, 2.0f, 0);
                return;
            }
        }
    }
    (void)now;
}
// Walk an out officer to his guard point, then post the guard.
// Batch 2 (BF5, B-10): the guard post, re-based per beat
// to a PERSON instead of the deploy-time midpoint — the
// partner's per-beat position selection (BackupPartnerTick:
// nearest custody ped within 20 m, recomputed every beat)
// lifted into the registry. The pure halves are factored
// below so the boot battery pins their boundaries; the
// scan itself mirrors the partner's (same eligible set,
// same 20 m bound, strict < keeps the earliest slot on
// an exact tie) with one deliberate line added: a dead
// custody ped is never a guard target.
constexpr float kBkGuardSuspectRange = 20.0f; // the partner's bound
constexpr float kBkGuardAnchorStale = 25.0f;  // the scene moved on
constexpr float kBkGuardWatchDist = 10.0f;   // UB's Watch position
// The fallback order, factored pure. 0 = guard the nearest
// live custody ped (a suspect is live within range); 1 =
// the officer's watch position (no suspect, and the officer
// has moved off the stored anchor, so the midpoint would
// leave the unit guarding empty ground); 2 = the shipped
// static midpoint (officer still at the scene).
int32_t BackupGuardFallbackLevel(bool hasSuspect,
                                 float officerAnchorDist) {
    if (hasSuspect) return 0;
    if (officerAnchorDist > kBkGuardAnchorStale) return 1;
    return 2;
}
// The 10 m watch position (UB's idiom): from the officer
// toward the unit's vehicle — the unit posts between the
// officer and his car — falling back to the officer's
// facing when the vehicle is gone or on top of him.
void BackupGuardWatchPoint(float ox, float oy, float oh, float vx,
                           float vy, bool hasVeh, float& gx,
                           float& gy) {
    float dx = vx - ox, dy = vy - oy;
    const float len = DoorSqrt(dx * dx + dy * dy);
    if (hasVeh && len > 1.0f) {
        gx = ox + dx / len * kBkGuardWatchDist;
        gy = oy + dy / len * kBkGuardWatchDist;
        return;
    }
    const float rad = oh * 0.017453292f;
    gx = ox + DoorCos(rad) * kBkGuardWatchDist;
    gy = oy - DoorSin(rad) * kBkGuardWatchDist;
}
// A guard-target candidate: the scan's live row (ped,
// position, live = entry live + exists + not dead).
struct BackupGuardCand {
    Ped ped;
    float x, y, z;
    bool live;
};
// Pure: the nearest live candidate within range of
// (px, py); strict < keeps the earliest on an exact tie
// (the partner's rule); -1 when none is in range.
int32_t BackupGuardNearestIdx(const BackupGuardCand* c, int32_t n,
                              float px, float py, float range) {
    int32_t best = -1;
    float bestD2 = range * range;
    for (int32_t i = 0; i < n; ++i) {
        if (!c[i].live) continue;
        const float dx = c[i].x - px, dy = c[i].y - py;
        const float d2 = dx * dx + dy * dy;
        if (d2 < bestD2) {
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}
// The per-beat guard post for an on-scene ground unit
// (outputs: point + the heading the pax flanks wrap
// around). The stored midpoint (u.guardX..Z, u.ah) is
// never overwritten here — it stays the level-2 fallback
// source and the service work point. The driver and the
// pax read the same fresh post, so the whole unit
// re-bases together; the shipped 8 m drag band inside
// BackupOfficerGuard is the hysteresis — an officer
// already guarding holds his post until the fresh point
// drags him past it, then re-walks.
void BackupGuardPost(BackupUnit& u, Ped playerPed, float& gx,
                     float& gy, float& gz, float& gh) {
    gx = u.guardX;
    gy = u.guardY;
    gz = u.guardZ;
    gh = u.ah;
    if (!playerPed || !ENTITY::DOES_ENTITY_EXIST(playerPed))
        return;
    Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
    BackupGuardCand cands[kCustodyCap];
    int32_t cn = 0;
    for (int32_t i = 0; i < kCustodyCap; ++i) {
        const CustodyEntry& e = g_custody[i];
        Ped cp = e.ped;
        const bool live =
            e.state != kCustFree && cp &&
            ENTITY::DOES_ENTITY_EXIST(cp) &&
            !ENTITY::IS_ENTITY_DEAD(cp, false);
        if (!live) continue;
        Vector3 cp2 = ENTITY::GET_ENTITY_COORDS(cp, true);
        cands[cn].ped = cp;
        cands[cn].x = cp2.x;
        cands[cn].y = cp2.y;
        cands[cn].z = cp2.z;
        cands[cn].live = true;
        ++cn;
    }
    const int32_t pick = BackupGuardNearestIdx(
        cands, cn, pp.x, pp.y, kBkGuardSuspectRange);
    if (pick >= 0) {
        // Level 0: beside the suspect — the partner's own
        // offset (1.2 m in world X), flanks around his
        // heading.
        gx = cands[pick].x + 1.2f;
        gy = cands[pick].y;
        gz = cands[pick].z;
        gh = ENTITY::GET_ENTITY_HEADING(cands[pick].ped);
        return;
    }
    const float adx = pp.x - u.ax, ady = pp.y - u.ay;
    const float officerAnchorDist = DoorSqrt(adx * adx + ady * ady);
    if (BackupGuardFallbackLevel(false, officerAnchorDist) != 1)
        return; // level 2: the shipped midpoint stands
    // Level 1: the officer's watch position, flanks around
    // his heading; ground-snapped like the deploy point.
    const bool hasVeh =
        u.veh && ENTITY::DOES_ENTITY_EXIST(u.veh);
    Vector3 vp = hasVeh ? ENTITY::GET_ENTITY_COORDS(u.veh, true)
                        : pp;
    const float oh = ENTITY::GET_ENTITY_HEADING(playerPed);
    BackupGuardWatchPoint(pp.x, pp.y, oh, vp.x, vp.y, hasVeh, gx,
                          gy);
    gz = u.az;
    if (g_sn.groundZ) {
        float g2 = 0;
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                MakeVec(gx, gy, pp.z + 40.0f), &g2, false, false))
            gz = g2;
    }
    gh = oh;
}
void BackupOfficerGuard(BackupUnit& u, Ped officer, bool& issued,
                        float gx, float gy, float gz) {
    (void)u; // the guard point arrives precomputed by the caller
    if (!officer || !ENTITY::DOES_ENTITY_EXIST(officer) ||
        ENTITY::IS_ENTITY_DEAD(officer, false))
        return;
    if (PED::IS_PED_IN_ANY_VEHICLE(officer, false)) return;
    ProbeBackupNatives();
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    const float dx = gx - op.x, dy = gy - op.y;
    const float d2 = dx * dx + dy * dy;
    if (!issued) {
        if (d2 > 2.5f * 2.5f) {
            if (g_bkn.goStraight)
                TASK::TASK_GO_STRAIGHT_TO_COORD(
                    officer, MakeVec(gx, gy, gz), 1.0f, -1, 0.0f, 0.5f);
        } else {
            if (g_bkn.guard)
                TASK::TASK_GUARD_CURRENT_POSITION(officer, 25.0f,
                                                  6.0f, true);
            issued = true;
        }
    } else if (d2 > 8.0f * 8.0f) {
        issued = false; // dragged off post: walk back next beat
    }
}
// --- Pursuit tactic (DECISION 5: PC auto, 2026-11-14) -------------
// LSPDFR+'s EnhancedPursuitAI keeps ONE global tactic
// (CurrentPursuitTactic, EnhancedPursuitAI.cs:26) with three
// states — Safe / SlightlyAggressive / FulloutAggressive —
// auto-selected from the PLAYER's geometry to the pursuit
// ped (:80-95): with both sides in vehicles, a player
// closer to the suspect's front than his back and within
// 40 m selects Slightly; a player over 130 m away selects
// Fullout; anything else is Safe; with either side on foot
// the tactic is Fullout. BackupTacticTick re-evaluates
// that selection on the 250 ms beat against the seam's
// suspect (this tree's one pursuit pair — U-P2-6's seam;
// PC orders every pursuit ped by distance and reads the
// nearest) and keeps the result in g_bkTactic; a change is
// logged once ("pursuit tactic <name>").
// The APPLICATION is per cop (PLUS-AI:138-183):
// SET_DRIVER_ABILITY 1.0 under every tactic, then
// SET_DRIVER_AGGRESSIVENESS 0.1 / 0.5 / 1.0 by tactic, with
// the chase ideal distance stacked under Safe and 0 under
// Slightly (Fullout issues a ground-vehicle chase task
// instead). This tree's joined units run no
// TASK_VEHICLE_CHASE — they hunt with DRIVE_TO_COORD and
// contain with TASK_VEHICLE_FOLLOW — and the game's own
// SET_TASK_VEHICLE_CHASE_* commands find that task by type
// and bail without it (build 2699 commands_task.cpp:4524,
// :4544), so the behaviour-flag half (32 stay-back /
// 8 boxing) and Fullout's chase task have no surface here
// and are never written. What does bind: the follow's own
// minimum-distance argument — the stacked distance of #4
// under Safe, 0 under Slightly/Fullout — and the two
// ped-level driver overrides, which the driving tasks
// consult.
// This replaces the tactic-lite profile of BACKUP
// MECHANICS #10, where the manual Hardcore toggle picked
// the chase profile (OFF convoy / ON boxing, 2 states):
// his 2026-11-14 Decision 5 chose PC's automatic model
// outright over keeping both. The toggle keeps its OTHER
// job — the auto-join unit type (SWAT only) in
// BackupPursuitJoinTick and the Pursuit page's manual
// request — and its menu row ("Hardcore joins", value
// "On (SWAT only)") names only that job, as it always did.
// The profile is latched per unit: the driver's pre-profile
// aggressiveness is read through GET_DRIVER_AGGRESSIVENESS
// (the effective value — the override if one is set, else the
// personality value; commands_ped.cpp:7891) before the first
// write and restored when the profile comes off (the
// pursuit ending under the unit). A tactic change under a
// latched unit rewrites only the aggressiveness. If any of
// the three natives fails to probe, nothing is written at
// all — no un-restorable override is ever left behind. The
// ability override is written with the profile and
// deliberately not restored: PC writes 1.0 under every
// tactic (the tactic-independent preamble, PLUS-AI:138).
constexpr int32_t kTacticSafe = 0;
constexpr int32_t kTacticSlightly = 1;
constexpr int32_t kTacticFullout = 2;
// The one live tactic (PC: the CurrentPursuitTactic
// static). Safe whenever no pursuit seam is live.
int32_t g_bkTactic = kTacticSafe;
// PC's selection, factored pure (EnhancedPursuitAI.cs:
// 80-95, the AutomaticAI branch): bothInVehicles says the
// player and the suspect are both seated; playerAhead
// says the player is closer to the point 4 m ahead of the
// suspect than to the point 4 m behind him; dist is the
// player's 3D distance to the suspect. Branch order is
// PC's own. The boot battery pins the truth table.
int32_t PursuitTacticSelect(bool bothInVehicles,
                            bool playerAhead, float dist) {
    if (!bothInVehicles) return kTacticFullout;
    if (playerAhead && dist < 40.0f) return kTacticSlightly;
    if (dist > 130.0f) return kTacticFullout;
    return kTacticSafe;
}
// PC's per-tactic aggressiveness (:160-183).
float PursuitTacticAggressiveness(int32_t tactic) {
    return tactic == kTacticSlightly
               ? 0.5f
               : (tactic == kTacticFullout ? 1.0f : 0.1f);
}
const char* PursuitTacticName(int32_t tactic) {
    return tactic == kTacticSlightly
               ? "slightly"
               : (tactic == kTacticFullout ? "fullout" : "safe");
}
float TacticDist3(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return DoorSqrt(dx * dx + dy * dy + dz * dz);
}
// The beat evaluation of the selection (BackupTick, 250 ms
// cadence, before the unit loop): geometry is the player's
// against the seam's suspect pair. The front/back points
// ride the suspect VEHICLE's frame (PC reads them off the
// suspect ped; a seated driver's frame is his car's). A
// beat that cannot read its inputs (probe pending, pair
// dissolving) leaves the standing tactic untouched.
void BackupTacticTick(Ped playerPed) {
    if (!g_bk.pursuitActive || !g_bk.pursuitPed ||
        !g_bk.pursuitVeh ||
        !ENTITY::DOES_ENTITY_EXIST(g_bk.pursuitPed) ||
        !ENTITY::DOES_ENTITY_EXIST(g_bk.pursuitVeh) ||
        !g_p2n.inAnyVeh)
        return;
    const bool bothInVeh =
        PED::IS_PED_IN_ANY_VEHICLE(playerPed, false) &&
        PED::IS_PED_IN_ANY_VEHICLE(g_bk.pursuitPed, false);
    bool ahead = false;
    float dist = 0.0f;
    if (bothInVeh) {
        const Vector3 pp =
            ENTITY::GET_ENTITY_COORDS(playerPed, true);
        const Vector3 sp =
            ENTITY::GET_ENTITY_COORDS(g_bk.pursuitPed, true);
        const Vector3 fp =
            ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                g_bk.pursuitVeh, MakeVec(0.0f, 4.0f, 0.0f));
        const Vector3 bp =
            ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                g_bk.pursuitVeh, MakeVec(0.0f, -4.0f, 0.0f));
        dist = TacticDist3(pp, sp);
        ahead = TacticDist3(pp, fp) < TacticDist3(pp, bp);
    }
    const int32_t t = PursuitTacticSelect(bothInVeh, ahead, dist);
    if (t != g_bkTactic) {
        g_bkTactic = t;
        StrBuf line;
        line.Add("pursuit tactic ");
        line.Add(PursuitTacticName(t));
        StopLogCp(line.buf);
        g_stationLogDirty = true;
    }
}
void BackupTacticApply(BackupUnit& u, int32_t tactic) {
    if (!u.driver) return;
    ProbeBackupNatives();
    if (!g_bkn.drvAbility || !g_bkn.drvAggr || !g_bkn.drvAggrGet)
        return;
    if (!u.tacticBox) {
        u.tacticAggr = PED::GET_DRIVER_AGGRESSIVENESS(u.driver);
        PED::SET_DRIVER_ABILITY(u.driver, 1.0f);
        PED::SET_DRIVER_AGGRESSIVENESS(
            u.driver, PursuitTacticAggressiveness(tactic));
        u.tacticApplied = tactic;
        u.tacticBox = true;
        return;
    }
    if (u.tacticApplied != tactic) {
        PED::SET_DRIVER_AGGRESSIVENESS(
            u.driver, PursuitTacticAggressiveness(tactic));
        u.tacticApplied = tactic;
    }
}
void BackupTacticRestore(BackupUnit& u) {
    if (!u.tacticBox) return;
    u.tacticBox = false;
    u.tacticApplied = -1;
    if (!u.driver || !ENTITY::DOES_ENTITY_EXIST(u.driver)) return;
    ProbeBackupNatives();
    if (g_bkn.drvAggr)
        PED::SET_DRIVER_AGGRESSIVENESS(u.driver, u.tacticAggr);
}
// --- Supervision (250 ms cadence; the only place unit state
// advances) -----------------------------------------------------------
// Batch 2 B-7: the coroner beats (defined with the EMS
// machine below, after its state + cause map).
void EmsCoronerBeat(BackupUnit& u, Ped playerPed, int32_t now);
void EmsCoronerFinish(BackupUnit& u, Ped body);
void BackupSuperviseUnit(int32_t slot, Ped playerPed, int32_t now) {
    BackupUnit& u = g_bk.units[slot];
    if (!u.used) return;
    switch (u.state) {
        case kBkLoading: {
            const bool vehOk =
                STREAMING::HAS_MODEL_LOADED(u.vehModel);
            // B5: every DISTINCT crew model must be in before
            // the unit spawns (crewModel[0] is pedModel).
            bool pedOk = STREAMING::HAS_MODEL_LOADED(u.pedModel);
            for (int32_t ord = 1; ord < 4 && pedOk; ++ord) {
                const uint32_t m = u.crewModel[ord];
                if (m && m != u.pedModel &&
                    !STREAMING::HAS_MODEL_LOADED(m))
                    pedOk = false;
            }
            const bool dogOk =
                u.type != kBkK9 ||
                STREAMING::HAS_MODEL_LOADED(
                    u.dogModel ? u.dogModel : 0x431FC24Cu);
            if (vehOk && pedOk && dogOk) {
                BackupSpawnUnit(slot);
            } else {
                // Keep the model requests alive while waiting
                // (2026-11-14, his "some backup never showed
                // up"): the request impl issues each model
                // ONCE, and under a pursuit's streaming load
                // a culled request never lands — the unit sat
                // out its whole 6 s deadline on a request the
                // game had dropped, then stood down. A
                // REQUEST_MODEL re-issue is idempotent; on
                // this cadence it costs nothing for a unit
                // whose models land in the normal window and
                // it is the difference between arriving and
                // never spawning for a chase join.
                STREAMING::REQUEST_MODEL(u.vehModel);
                STREAMING::REQUEST_MODEL(u.pedModel);
                for (int32_t ord = 1; ord < 4; ++ord) {
                    const uint32_t m = u.crewModel[ord];
                    if (m && m != u.pedModel)
                        STREAMING::REQUEST_MODEL(m);
                }
                if (u.type == kBkK9)
                    STREAMING::REQUEST_MODEL(
                        u.dogModel ? u.dogModel : 0x431FC24Cu);
                if (now > u.deadline) {
                    BackupFeedUnit(u,
                                   "unavailable - unit stood down");
                    if (u.pursuit) {
                        // A pursuit join that dies in loading
                        // is named in the log (never silent),
                        // and the join ladder replaces it on
                        // its next beat instead of waiting out
                        // the 15-20 s cadence it set when the
                        // request merely REGISTERED — a
                        // registered request was being counted
                        // as a join that then never arrived.
                        BackupLog("loadfail", u.type, slot);
                        g_bk.nextJoinAt = now;
                    }
                    BackupFreeUnit(slot);
                }
            }
            break;
        }
        case kBkEnroute: {
            if (!u.veh || !ENTITY::DOES_ENTITY_EXIST(u.veh) ||
                !u.driver || !ENTITY::DOES_ENTITY_EXIST(u.driver) ||
                ENTITY::IS_ENTITY_DEAD(u.driver, false)) {
                BackupFreeUnit(slot);
                break;
            }
            // Pursuit units hunt the seam's suspect, not a park
            // point, while the pursuit state is live.
            if (u.pursuit && g_bk.pursuitActive && g_bk.pursuitVeh &&
                ENTITY::DOES_ENTITY_EXIST(g_bk.pursuitVeh)) {
                Vector3 tp = ENTITY::GET_ENTITY_COORDS(
                    g_bk.pursuitVeh, true);
                Vector3 vp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
                const float dx = tp.x - vp.x, dy = tp.y - vp.y;
                const float d2 = dx * dx + dy * dy;
                // Pursuit tactic (DECISION 5): the chase
                // profile is the auto tactic BackupTacticTick
                // evaluated this beat into g_bkTactic — Safe
                // holds the stacked follow distance below at
                // aggressiveness 0.1; Slightly / Fullout close
                // the follow to 0 at 0.5 / 1.0
                // (BackupTacticApply). No toggle is read here
                // anymore: the Hardcore toggle's profile job
                // ended with Decision 5 (its join typing in
                // BackupPursuitJoinTick is untouched). Ground
                // units only: the air slot is supervised
                // airborne and never enters this branch,
                // matching PC's ground-vehicle cop set
                // (PLUS-AI:106-122).
                BackupTacticApply(u, g_bkTactic);
                // Chase-distance stacking (BACKUP MECHANICS #4;
                // LSPDFR+ orders the cops in a pursuit by
                // distance to the suspect and increments each
                // cop's ideal chase distance by 15 m —
                // PLUS-AI:128, :147). On this tree's follow
                // surface the stack is per-unit indexed off the
                // flat base the single unit holds today: the
                // joined unit nearest the suspect follows at
                // 12 m, the next at 27, the third at 42 — so
                // joined units string out in convoy instead of
                // bunching on the suspect's bumper. The rank is
                // recomputed every beat from live positions
                // over the joined ground pursuit set (the air
                // slot never enters this branch; a unit still
                // loading holds no rank), exact ties break to
                // the lower slot, so a unit joining deepens the
                // stack and a unit leaving contracts it back.
                // The follow's engage radius is the unit's own
                // stacked distance when that exceeds the flat
                // 32 m containment radius — a 42 m follow
                // distance can never be held inside a 32 m
                // gate — and 32 m exactly for ranks 0/1, as
                // before. Follow speed 30 and hunt speed 32
                // are unchanged.
                int32_t chaseRank = 0;
                for (int32_t j = 0; j < kBkGroundCap; ++j) {
                    if (j == slot) continue;
                    const BackupUnit& o = g_bk.units[j];
                    if (!o.used || !o.pursuit ||
                        o.state != kBkEnroute || !o.veh ||
                        !ENTITY::DOES_ENTITY_EXIST(o.veh))
                        continue;
                    Vector3 op = ENTITY::GET_ENTITY_COORDS(
                        o.veh, true);
                    const float odx = tp.x - op.x,
                                ody = tp.y - op.y;
                    const float od2 = odx * odx + ody * ody;
                    if (od2 < d2 || (od2 == d2 && j < slot))
                        ++chaseRank;
                }
                // Under Slightly / Fullout the ideal
                // distance is 0 whatever the rank
                // (PLUS-AI:162-178); the engage radius below
                // still resolves to 32 m, so the fold-in
                // geometry is unchanged.
                const int32_t followDist =
                    g_bkTactic == kTacticSafe
                        ? 12 + 15 * chaseRank
                        : 0;
                const float engage =
                    followDist > 32 ? float(followDist) : 32.0f;
                if (d2 < engage * engage) {
                    // Merged (BACKUP MECHANICS #9 fold-in): the
                    // follow owns the unit from here, at its
                    // stacked distance — an intercept that
                    // reaches the suspect ends exactly like any
                    // other joiner's hunt.
                    u.intercept = false;
                    if (g_sn.followTask)
                        TASK::TASK_VEHICLE_FOLLOW(
                            u.driver, u.veh, g_bk.pursuitVeh, 30.0f,
                            786468, followDist);
                } else if (now >= u.stageAt + 2000) {
                    u.stageAt = now;
                    if (g_sn.driveToCoord) {
                        Vector3 target = tp;
                        if (u.intercept) {
                            // The intercept course (BACKUP
                            // MECHANICS #9): while the unit is
                            // still ahead of the suspect along
                            // his course, it drives the lead
                            // point (BackupPursuitLeadPoint) —
                            // the tree's shape of PC's in-front
                            // drive (LSPDFR-CHASE:7902ff). Once
                            // the suspect reaches or passes the
                            // unit (the along-course term stops
                            // being negative — a U-turn flips it
                            // too), the intercept is over and
                            // the plain hunt owns the unit.
                            const float sh =
                                ENTITY::GET_ENTITY_HEADING(
                                    g_bk.pursuitVeh);
                            const float rad =
                                sh * 0.017453292f;
                            const float along =
                                dx * DoorSin(rad) +
                                dy * DoorCos(rad);
                            if (along >= 0.0f) {
                                u.intercept = false;
                            } else {
                                target = BackupPursuitLeadPoint(
                                    tp, sh,
                                    ENTITY::GET_ENTITY_SPEED(
                                        g_bk.pursuitVeh),
                                    vp);
                            }
                        }
                        TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                            u.driver, u.veh, target, 32.0f, 0,
                            int32_t(u.vehModel), 786468, 8.0f,
                            1.0f);
                    }
                }
                break;
            }
            Vector3 vp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
            const float dx = u.parkX - vp.x, dy = u.parkY - vp.y;
            const float d2 = dx * dx + dy * dy;
            if (u.ems && g_sn.driveToCoord && u.driver &&
                ENTITY::DOES_ENTITY_EXIST(u.driver)) {
                // Better EMS driving model (INI [Response]):
                // the response speed follows the road — 30 on a
                // far run (the highway leg), 18 normal, 12 with
                // no road node at the unit (dirt), 8 inside the
                // near-scene 60 m. The drive task is re-issued
                // only when the band changes.
                const float distNow = DoorSqrt(d2);
                int32_t band = 18;
                if (distNow <= 60.0f) {
                    band = 8;
                } else {
                    bool onRoad = true;
                    if (g_tmn.nodeHead) {
                        Vector3 node;
                        float nh = 0;
                        onRoad =
                            PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                                vp, &node, &nh, 1, 3.0f, 0.0f);
                    }
                    if (!onRoad)
                        band = 12;
                    else if (distNow > 300.0f)
                        band = 30;
                }
                if (band != u.emsBand) {
                    u.emsBand = band;
                    TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                        u.driver, u.veh,
                        MakeVec(u.parkX, u.parkY, u.parkZ),
                        float(band), 0, int32_t(u.vehModel), 786603,
                        6.0f, 1.0f);
                }
            }
            // Arrival slowdown ramp (BACKUP MECHANICS #2,
            // mirroring PC's approach / final floors —
            // LSPDFR-DRIVE:1493-1498, :1976): a non-EMS unit
            // cruises at its response speed until the arrival
            // radii this supervision already uses — inside
            // 30 m (the deadline-settle radius) the drive is
            // re-issued capped at 20 m/s, inside 9 m (the
            // generic arrival-test radius) at 12 m/s — so the
            // unit eases off instead of running full response
            // speed into the park point and settling by
            // deadline. The issued speed is min(cruise, cap):
            // Code 3 runs 30 / 20 / 12, Code 2 20 / 20 / 12,
            // Code 1 13 / 13 / 12. Re-issued only on a band
            // change (the EMS banding's shape, above),
            // including a restore to full cruise if the unit
            // is knocked back out past 30 m. Spawn and the
            // deadline retry are fresh cruise legs and record
            // band 0. EMS units
            // keep their own banding (above); pursuit units
            // never reach here (their branch breaks out) —
            // a pursuit join is not slowed. The block sits
            // before the stop creep: on a beat where both
            // would fire, the creep's issue is the later one
            // and stands, and the band recorded here means no
            // later band issue stomps the creep.
            if (!u.ems && g_sn.driveToCoord) {
                const int32_t band = d2 <= 9.0f * 9.0f     ? 2
                                     : d2 <= 30.0f * 30.0f ? 1
                                                           : 0;
                if (band != u.arrBand) {
                    u.arrBand = band;
                    const float cruise = u.code == 3   ? 30.0f
                                         : u.code == 2 ? 20.0f
                                                       : 13.0f;
                    const float cap = band == 2   ? 12.0f
                                      : band == 1 ? 20.0f
                                                  : cruise;
                    TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                        u.driver, u.veh,
                        MakeVec(u.parkX, u.parkY, u.parkZ),
                        cruise < cap ? cruise : cap, 0,
                        int32_t(u.vehModel),
                        u.code == 3 ? 786468 : 786603,
                        u.stopCtx ? 1.0f : 6.0f, 1.0f);
                }
            }
            // Stop context settle: a stop unit is only
            // "arrived" within 3 m of its queue point (the
            // generic 9 m deployed units up to 9 m short, in
            // the approach lane — StarkillerVv's mid-lane
            // photo), and a stop unit stalled short of the
            // point (blocked on its approach, speed gone)
            // creeps the rest of the way on a 2 s beat at the
            // tight 1.0 m TargetRadius instead of deploying
            // where it stalled. stageAt is this state's own
            // beat here (the pursuit branch above returns
            // before this code; the EMS band never touches
            // it). Non-stop units keep the 9 m radius and the
            // deadline-only retry byte-for-byte.
            if (u.stopCtx && d2 >= 3.0f * 3.0f &&
                ENTITY::GET_ENTITY_SPEED(u.veh) < 0.5f &&
                now >= u.stageAt + 2000) {
                u.stageAt = now;
                if (g_sn.driveToCoord)
                    TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                        u.driver, u.veh,
                        MakeVec(u.parkX, u.parkY, u.parkZ), 8.0f, 0,
                        int32_t(u.vehModel),
                        u.code == 3 ? 786468 : 786603, 1.0f, 1.0f);
            }
            const float arrR = u.stopCtx ? 3.0f : 9.0f;
            if (d2 < arrR * arrR) {
                const float spd =
                    ENTITY::GET_ENTITY_SPEED(u.veh);
                if (spd < 1.0f || now > u.deadline)
                    BackupDeployUnit(slot);
            } else if (now > u.deadline) {
                if (d2 < 30.0f * 30.0f) {
                    BackupDeployUnit(slot); // settles where it sits
                } else if (u.retried == 0) {
                    u.retried = 1;
                    u.deadline = now + 60000;
                    u.arrBand = 0; // fresh cruise leg (arrival ramp)
                    if (g_sn.driveToCoord)
                        TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                            u.driver, u.veh,
                            MakeVec(u.parkX, u.parkY, u.parkZ),
                            u.code == 3   ? 30.0f
                            : u.code == 2 ? 20.0f
                                          : 13.0f,
                            0,
                            int32_t(u.vehModel),
                            u.code == 3 ? 786468 : 786603,
                            u.stopCtx ? 1.0f : 6.0f, 1.0f);
                } else {
                    BackupFeedUnit(u, "could not reach - stood down");
                    BackupDismissUnit(slot, false);
                }
            }
            break;
        }
        case kBkOnScene: {
            // Vehicle destroyed: the crew carries on on foot; the
            // handle is forgotten (the game owns the wreck).
            if (u.veh && !ENTITY::DOES_ENTITY_EXIST(u.veh)) u.veh = 0;
            const bool drvAlive =
                u.driver && ENTITY::DOES_ENTITY_EXIST(u.driver) &&
                !ENTITY::IS_ENTITY_DEAD(u.driver, false);
            // B5: the whole crew counts — a unit is down when
            // NO officer is left, not when its first two fall.
            bool alive[4];
            bool anyAlive = false;
            for (int32_t ord = 0; ord < 4; ++ord) {
                const Ped o = BackupUnitOfficer(u, ord);
                alive[ord] = o && ENTITY::DOES_ENTITY_EXIST(o) &&
                             !ENTITY::IS_ENTITY_DEAD(o, false);
                if (alive[ord]) anyAlive = true;
            }
            if (!anyAlive) {
                BackupFreeUnit(slot); // the whole crew is down
                break;
            }
            if (BackupIsServiceType(u.type)) {
                if (u.ems) {
                    // Better EMS: the incident machine drives
                    // this crew (medics treat patients); the
                    // generic service walk + timer does not run.
                    break;
                }
                // Crew walks to the work point (the guard point
                // fields carry it), works, clears itself.
                // Batch 2 B-7: the coroner's doctors take PC's
                // posts at the body (driver right-forward,
                // second doctor left-behind) instead of the
                // generic body-point / driver-flank posts.
                Vector3 corDrv, corPax;
                bool corBody = false;
                if (u.type == kBkCoroner && u.workStage == 1) {
                    Ped body = EmsCoronerBodyPed();
                    if (body && ENTITY::DOES_ENTITY_EXIST(body)) {
                        Vector3 bp =
                            ENTITY::GET_ENTITY_COORDS(body, true);
                        const float bh =
                            ENTITY::GET_ENTITY_HEADING(body);
                        corDrv = CalloutOffset(bp, bh, 1.0f, 2.4f);
                        corPax = CalloutOffset(bp, bh, -1.0f, -2.0f);
                        corBody = true;
                    }
                }
                if (drvAlive) {
                    if (corBody)
                        BackupOfficerGuard(u, u.driver, u.guardA,
                                           corDrv.x, corDrv.y,
                                           corDrv.z);
                    else
                        BackupOfficerGuard(u, u.driver, u.guardA,
                                           u.guardX, u.guardY,
                                           u.guardZ);
                }
                for (int32_t ord = 1; ord < 4; ++ord) {
                    if (!alive[ord]) continue;
                    if (corBody && ord == 1) {
                        BackupOfficerGuard(
                            u, BackupUnitOfficer(u, ord),
                            BackupUnitGuardFlag(u, ord), corPax.x,
                            corPax.y, corPax.z);
                        continue;
                    }
                    Vector3 ap = ENTITY::GET_ENTITY_COORDS(u.driver,
                                                           true);
                    BackupOfficerGuard(
                        u, BackupUnitOfficer(u, ord),
                        BackupUnitGuardFlag(u, ord), ap.x + float(ord),
                        ap.y, ap.z);
                }
                // Batch 2 B-7: the photo / tend beats
                // (opportunistic inside the 20 s window).
                if (corBody) EmsCoronerBeat(u, playerPed, now);
                if (u.workStage != 2 && now >= u.workAt) {
                    const bool hadBody = u.workStage == 1;
                    u.workStage = 2;
                    if (u.type == kBkAmbulance) {
                        Notify(hadBody
                                   ? "EMS: patient loaded - clearing"
                                   : "EMS: clearing");
                    } else if (u.type == kBkFiretruck) {
                        Notify("Fire: scene declared safe - clearing");
                    } else {
                        // Coroner: arm the autopsy report (B7).
                        Ped body = EmsCoronerBodyPed();
                        g_bk.reportCause = -1; // Batch 2 B-7:
                        // the legacy canned text, unless the
                        // finish reads a real cause below.
                        if (body && ENTITY::DOES_ENTITY_EXIST(body)) {
                            const int32_t ps =
                                PersonaEnsureSlot(int32_t(body));
                            if (ps >= 0 && g_core.personas[ps].ready &&
                                g_core.personas[ps].seed != 0) {
                                g_bk.reportSeed =
                                    g_core.personas[ps].seed;
                                g_bk.reportGender =
                                    g_core.personas[ps].gender;
                                g_bk.reportNamed = true;
                            } else {
                                g_bk.reportNamed = false;
                                g_bk.reportSeed =
                                    uint32_t(body) * 2654435761u;
                            }
                            // Batch 2 B-7: the real cause, the
                            // bag, the 15 m/s cruise away.
                            EmsCoronerFinish(u, body);
                            g_bk.reportPending = true;
                            g_bk.reportAt = now + 40000;
                            Notify("Coroner: examination complete - "
                                   "clearing (report to follow)");
                        } else {
                            Notify("Coroner: no body at the scene - "
                                   "clearing");
                        }
                    }
                    BackupDismissUnit(slot, false);
                }
                break;
            }
            const bool felonyHold =
                g_bk.felonyActive && g_bk.felonyMoved[slot];
            // Batch 2 (BF5, B-10): the guard post for this
            // beat — a person, not the deploy midpoint. The
            // driver guards at the post point and the pax
            // hold its flanks, so the whole unit re-bases
            // together. The service branch above keeps the
            // work point; the felony hold skips guards.
            float pgx = u.guardX, pgy = u.guardY, pgz = u.guardZ;
            float pgh = u.ah;
            if (!felonyHold) BackupGuardPost(u, playerPed, pgx, pgy,
                                             pgz, pgh);
            if (drvAlive && !felonyHold)
                BackupOfficerGuard(u, u.driver, u.guardA, pgx, pgy,
                                   pgz);
            if (!felonyHold) {
                // Passengers hold the post's flanks: the pax
                // at the shipped near-side post, further
                // officers stepping out along the same axis,
                // alternating sides (B5) — centred on the
                // fresh post now, not the stored anchor.
                const float rad = pgh * 0.017453292f;
                for (int32_t ord = 1; ord < 4; ++ord) {
                    if (!alive[ord]) continue;
                    const float side = (ord % 2 == 1) ? 1.0f : -1.0f;
                    const float dist =
                        2.5f + float((ord - 1) / 2) * 2.0f;
                    const float gx = pgx + DoorCos(rad) * side * dist;
                    const float gy = pgy - DoorSin(rad) * side * dist;
                    BackupOfficerGuard(u, BackupUnitOfficer(u, ord),
                                       BackupUnitGuardFlag(u, ord), gx,
                                       gy, pgz);
                }
            }
            if (now >= u.assistAt) {
                u.assistAt = now + 2000;
                for (int32_t ord = 0; ord < 4; ++ord)
                    if (alive[ord])
                        BackupOfficerAssist(BackupUnitOfficer(u, ord),
                                            playerPed, now);
            }
            break;
        }
        case kBkAirborne: {
            if (!u.veh || !ENTITY::DOES_ENTITY_EXIST(u.veh) ||
                !u.driver || ENTITY::IS_ENTITY_DEAD(u.driver, false)) {
                BackupFreeUnit(slot);
                break;
            }
            // Batch 2 (BF5, B-14): the orbit follows a LIVE
            // target now, not the dispatch point. The anchor
            // (u.ax..az) is re-stored every supervision beat
            // and the identical CIRCLE mission re-tasked onto
            // it: a pursuit-flagged unit anchors on the seam
            // suspect's live vehicle position; any other air
            // unit anchors on the officer's live position.
            // The 60 m drift rule is gone — the re-task call
            // is the same one it already issued. Source
            // reading (build 2699 commands_task.cpp:3856):
            // the native builds a FRESH CTaskControlVehicle
            // per issue, so a per-beat re-task restarts the
            // mission each beat — the heli trails the moving
            // target instead of settling into a stable
            // circle. That is the intended shape here (the
            // heli stays over the action, E-3); whether it
            // reads as a trail or a circle is a hardware
            // row, and a distance-threshold re-task is the
            // follow-up if the trail reads wrong.
            if (u.pursuit && g_bk.pursuitActive && g_bk.pursuitVeh &&
                ENTITY::DOES_ENTITY_EXIST(g_bk.pursuitVeh)) {
                Vector3 tp = ENTITY::GET_ENTITY_COORDS(
                    g_bk.pursuitVeh, true);
                u.ax = tp.x;
                u.ay = tp.y;
                u.az = tp.z;
                ProbeBackupNatives();
                if (g_bkn.heliMission)
                    TASK::TASK_HELI_MISSION(
                        u.driver, u.veh, 0, 0,
                        MakeVec(u.ax, u.ay, u.az), 9, 40.0f,
                        55.0f, u.ah, 45, 30, -1.0f, 0);
            } else if (playerPed &&
                       ENTITY::DOES_ENTITY_EXIST(playerPed)) {
                Vector3 op = ENTITY::GET_ENTITY_COORDS(playerPed,
                                                       true);
                u.ax = op.x;
                u.ay = op.y;
                u.az = op.z;
                ProbeBackupNatives();
                if (g_bkn.heliMission)
                    TASK::TASK_HELI_MISSION(
                        u.driver, u.veh, 0, 0,
                        MakeVec(u.ax, u.ay, u.az), 9, 40.0f,
                        55.0f, u.ah, 45, 30, -1.0f, 0);
            }
            // Spotlight at night (prep section 2).
            ProbeBackupNatives();
            if (g_bkn.searchlight && g_bkn.clockHours) {
                const int32_t h = CLOCK::GET_CLOCK_HOURS();
                const bool night = h >= 20 || h < 6;
                if (night != u.lightSet) {
                    VEHICLE::SET_VEHICLE_SEARCHLIGHT(u.veh, night,
                                                     false);
                    u.lightSet = night;
                }
            }
            break;
        }
        case kBkLeaving: {
            if (!u.veh || !ENTITY::DOES_ENTITY_EXIST(u.veh)) {
                BackupFreeUnit(slot);
                break;
            }
            Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
            Vector3 vp = ENTITY::GET_ENTITY_COORDS(u.veh, true);
            const float dx = vp.x - pp.x, dy = vp.y - pp.y;
            const float d2 = dx * dx + dy * dy;
            const float far =
                BackupIsAirType(u.type)
                    ? 250.0f * 250.0f
                    : (u.releaseFar > 0.0f ? u.releaseFar * u.releaseFar
                                           : 130.0f * 130.0f);
            // A hospital run (departMode 1) is owned by its
            // destination, not by range or the stage clock: the
            // EMS machine frees the unit when it arrives.
            if (!(u.departMode == 1 && !u.depArrived) &&
                (d2 > far || now > u.stageAt + 90000)) {
                BackupFreeUnit(slot);
                break;
            }
            if (u.departMode == 1 && !u.depArrived) {
                const float ddx = u.depX - vp.x, ddy = u.depY - vp.y;
                if (ddx * ddx + ddy * ddy < 15.0f * 15.0f)
                    u.depArrived = true;
            }
            if (BackupIsAirType(u.type)) break;
            if (u.workStage == 0) {
                // Boarding: crew into the car (warp fallback at
                // 5 s, the custody place pattern), then roll.
                auto seated = [](Ped p) {
                    return !p || !ENTITY::DOES_ENTITY_EXIST(p) ||
                           ENTITY::IS_ENTITY_DEAD(p, false) ||
                           PED::IS_PED_IN_ANY_VEHICLE(p, false);
                };
                // B5: every officer boards his own seat
                // (ordinal - 1); the dog keeps the back seat.
                bool allSeated = true;
                for (int32_t ord = 0; ord < 4; ++ord) {
                    const Ped o = BackupUnitOfficer(u, ord);
                    if (!seated(o)) allSeated = false;
                    if (g_cun.enterVeh && now > u.stageAt + 100) {
                        if (!seated(o))
                            TASK::TASK_ENTER_VEHICLE(o, u.veh, -1,
                                                     ord - 1, 2.0f, 0,
                                                     nullptr);
                    }
                    if (now > u.stageAt + 5000 && !seated(o))
                        PED::SET_PED_INTO_VEHICLE(o, u.veh, ord - 1);
                }
                if (!seated(u.dog) && g_cun.enterVeh &&
                    now > u.stageAt + 100)
                    TASK::TASK_ENTER_VEHICLE(u.dog, u.veh, -1, 1,
                                             2.0f, 0, nullptr);
                if (now > u.stageAt + 5000) {
                    if (!seated(u.dog))
                        PED::SET_PED_INTO_VEHICLE(u.dog, u.veh, 1);
                }
                if (allSeated && (seated(u.dog) || u.dog == 0)) {
                    u.workStage = 1;
                    if (u.driver &&
                        ENTITY::DOES_ENTITY_EXIST(u.driver) &&
                        !ENTITY::IS_ENTITY_DEAD(u.driver, false)) {
                        if (u.departMode == 1 && g_sn.driveToCoord) {
                            // Better EMS hospital run: drive to
                            // the delivery point at the INI's
                            // hospital speed (18).
                            TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                                u.driver, u.veh,
                                MakeVec(u.depX, u.depY, u.depZ),
                                u.depSpeed, 0, int32_t(u.vehModel),
                                786603, 8.0f, 1.0f);
                        } else if (g_sn.driveWander) {
                            TASK::TASK_VEHICLE_DRIVE_WANDER(
                                u.driver, u.veh,
                                u.departMode == 2 ? u.depSpeed : 18.0f,
                                786603);
                        }
                    }
                }
            }
            break;
        }
        default:
            break;
    }
}

// --- Partner (prep section 3) ---------------------------------------
void BackupPartnerToggle() {
    if (g_bk.partnerOn || g_bk.partnerStage != 0) {
        // Off: he walks away and the game takes him at range.
        g_bk.partnerOn = false;
        if (g_bk.partnerStage == 2) {
            g_bk.partnerStage = 3;
            g_bk.partnerAt = MISC::GET_GAME_TIMER() + 30000;
            Ped p = g_bk.partnerPed;
            Ped playerPed = 0;
            if (p && PlayerReady(playerPed)) {
                if (PED::IS_PED_IN_ANY_VEHICLE(p, false) &&
                    g_sn.leaveVeh)
                    TASK::TASK_LEAVE_VEHICLE(
                        p, PED::GET_VEHICLE_PED_IS_IN(p, false), 0);
                if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(p);
                ProbeBackupNatives();
                if (g_bkn.goStraight) {
                    Vector3 pp = ENTITY::GET_ENTITY_COORDS(
                        playerPed, true);
                    Vector3 mp = ENTITY::GET_ENTITY_COORDS(p, true);
                    TASK::TASK_GO_STRAIGHT_TO_COORD(
                        p,
                        MakeVec(mp.x + (mp.x - pp.x) * 3.0f,
                                mp.y + (mp.y - pp.y) * 3.0f, mp.z),
                        1.0f, -1, 0.0f, 0.5f);
                }
            }
        } else {
            // Toggled off mid-load (stage 1): the in-flight
            // request is abandoned, so its model is released
            // here (audit J-05a). Stage 3 reaches this branch
            // too, but its model was already released at the
            // spawn — never twice.
            if (g_bk.partnerStage == 1)
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    g_bk.partnerModel);
            g_bk.partnerStage = 0;
        }
        Notify("Partner: off duty - heading in");
        return;
    }
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    const int32_t region = BackupPlayerRegion(ped);
    // B-10: the partner resolves agency through the region
    // matrix like every registry unit — a partner requested
    // downtown is LSPD even when the officer wears a sheriff
    // outfit (he used to inherit the player's agency) — and
    // he is picked as a one-man crew seat from the resolved
    // agency's loadout, inventory bound to his entry (B-3).
    Vector3 ppc = ENTITY::GET_ENTITY_COORDS(ped, true);
    const int32_t agency = BackupResolveAgency(
        kBkLocalPatrol, region,
        BackupPointOnHighway(ppc.x, ppc.y, ppc.z));
    const int32_t loadoutIdx = BackupPickLoadout(agency, 0);
    uint32_t model = 0;
    int32_t inv = -1;
    if (!BackupPickCrewSeat(kBkLocalPatrol, region, agency,
                            loadoutIdx, CalloutRand(0, 100000), model,
                            inv)) {
        Notify("Partner: no officer available");
        return;
    }
    g_bk.partnerOn = true;
    g_bk.partnerStage = 1;
    g_bk.partnerModel = model;
    g_bk.partnerAgency = agency;
    g_bk.partnerInv = inv;
    STREAMING::REQUEST_MODEL(model);
    g_bk.partnerAt = MISC::GET_GAME_TIMER() + 6000;
    Notify("Partner: officer en route");
}
void BackupPartnerTick(Ped playerPed, int32_t now) {
    // Blip variety (2026-11-14): the partner mark stands only
    // while he is active — any stand-down (stage 0/1/3, the
    // ped released) retires it here, whatever path got there.
    if (g_bk.partnerBlip &&
        (g_bk.partnerStage != 2 || !g_bk.partnerPed))
        StopRemoveBlip(g_bk.partnerBlip);
    if (g_bk.partnerStage == 0) return;
    if (g_bk.partnerStage == 1) {
        if (STREAMING::HAS_MODEL_LOADED(g_bk.partnerModel)) {
            Vector3 spawn;
            float sh = 0;
            Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
            // selfSlot -1: the partner is outside the unit
            // registry, so the #5 rotation/exclusivity do not
            // apply to his spawn (pre-#5 behaviour exactly).
            BackupFindSpawnNode(pp.x, pp.y, pp.z,
                                ENTITY::GET_ENTITY_HEADING(playerPed),
                                55.0f, spawn, sh, -1);
            Ped p = PED::CREATE_PED(6, g_bk.partnerModel, spawn, sh,
                                    false, false);
            // The model request pairs at the spawn, success or
            // failure (the tree's CREATE_PED pattern; audit
            // J-05a): partnerModel is request bookkeeping only —
            // nothing re-reads it after stage 1, so no respawn
            // can need the pin held.
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                g_bk.partnerModel);
            if (!p) { g_bk.partnerStage = 0; g_bk.partnerOn = false; return; }
            g_bk.partnerPed = p;
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, true, true);
            PED::SET_PED_DEFAULT_COMPONENT_VARIATION(p);
            BackupArmOfficer(p, g_bk.partnerAgency, g_bk.partnerInv);
            g_bk.partnerStage = 2;
            // Blip variety (2026-11-14): the partner wears the
            // catalogue's own partner icon (171) — it stands
            // while he is active and the supervision at this
            // tick's head retires it with his stand-down.
            ProbeStopNatives();
            if (g_sn.blipAdd) {
                g_bk.partnerBlip = HUD::ADD_BLIP_FOR_ENTITY(p);
                if (g_bk.partnerBlip) {
                    BlipGraveyardForget(g_bk.partnerBlip);
                    BlipSetSprite(g_bk.partnerBlip,
                                  171); // GANG_COPS_PARTNER
                    if (g_sn.blipColour)
                        HUD::SET_BLIP_COLOUR(g_bk.partnerBlip, 3);
                }
            }
            Notify("Partner: on scene");
        } else if (now > g_bk.partnerAt) {
            // Load-timeout stand-down: the abandoned request is
            // released here (audit J-05a).
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                g_bk.partnerModel);
            g_bk.partnerStage = 0;
            g_bk.partnerOn = false;
            Notify("Partner: unavailable");
        }
        return;
    }
    Ped p = g_bk.partnerPed;
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) {
        g_bk.partnerPed = 0;
        g_bk.partnerStage = 0;
        g_bk.partnerOn = false;
        return;
    }
    if (ENTITY::IS_ENTITY_DEAD(p, false)) {
        Notify("Partner is down");
        if (g_sn.pedDone) ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
        g_bk.partnerPed = 0;
        g_bk.partnerStage = 0;
        g_bk.partnerOn = false;
        return;
    }
    if (g_bk.partnerStage == 3) {
        // Leaving: released once he is out of the way (the walk
        // was issued at the toggle).
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
        Vector3 mp = ENTITY::GET_ENTITY_COORDS(p, true);
        const float dx = mp.x - pp.x, dy = mp.y - pp.y;
        if (dx * dx + dy * dy > 60.0f * 60.0f ||
            now > g_bk.partnerAt) {
            if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(p);
            if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(p, false);
            if (g_sn.pedDone)
                ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
            g_bk.partnerPed = 0;
            g_bk.partnerStage = 0;
        }
        return;
    }
    // Stage 2, active. Riding with the player beats everything.
    const bool playerInVeh =
        PED::IS_PED_IN_ANY_VEHICLE(playerPed, false);
    const bool partnerInVeh = PED::IS_PED_IN_ANY_VEHICLE(p, false);
    if (playerInVeh) {
        Vehicle pv = PED::GET_VEHICLE_PED_IS_IN(playerPed, false);
        if (pv && !partnerInVeh) {
            Vector3 vp = ENTITY::GET_ENTITY_COORDS(pv, true);
            Vector3 mp = ENTITY::GET_ENTITY_COORDS(p, true);
            const float dx = vp.x - mp.x, dy = vp.y - mp.y;
            if (dx * dx + dy * dy < 14.0f * 14.0f) {
                if (g_cun.enterVeh &&
                    VEHICLE::GET_PED_IN_VEHICLE_SEAT(pv, 0, false) == 0) {
                    TASK::TASK_ENTER_VEHICLE(p, pv, -1, 0, 2.0f, 0,
                                             nullptr);
                    g_bk.partnerSeatAt = now + 6000;
                }
            } else if (g_cun.goToEnt) {
                TASK::TASK_GO_TO_ENTITY(p, pv, -1, 3.0f, 2.0f, 2.0f, 0);
            }
        } else if (pv && partnerInVeh &&
                   PED::GET_VEHICLE_PED_IS_IN(p, false) == pv) {
            g_bk.partnerVeh = pv;
            if (now > g_bk.partnerSeatAt && g_bk.partnerSeatAt != 0 &&
                VEHICLE::GET_PED_IN_VEHICLE_SEAT(pv, 0, false) != p) {
                // The enter task stalled: warp into the free seat.
                if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(pv, 0, false) == 0)
                    PED::SET_PED_INTO_VEHICLE(p, pv, 0);
                g_bk.partnerSeatAt = 0;
            }
        }
        return;
    }
    if (partnerInVeh) {
        if (g_sn.leaveVeh) {
            Vehicle pv = PED::GET_VEHICLE_PED_IS_IN(p, false);
            TASK::TASK_LEAVE_VEHICLE(p, pv, 0);
        }
        g_bk.partnerVeh = 0;
        return;
    }
    BackupOfficerAssist(p, playerPed, now);
    // Working position: passenger side of the stop car during a
    // stopped stop; beside a prisoner when one is near; else at
    // the player's shoulder.
    Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
    Vector3 mp = ENTITY::GET_ENTITY_COORDS(p, true);
    float tx = pp.x, ty = pp.y, tz = pp.z;
    float stopDist = 1.8f;
    bool hold = false;
    if (StopActive() && g_stop.phase == 2 && g_stop.veh &&
        ENTITY::DOES_ENTITY_EXIST(g_stop.veh)) {
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_stop.veh, true);
        const float vh = ENTITY::GET_ENTITY_HEADING(g_stop.veh);
        const float rad = vh * 0.017453292f;
        tx = vp.x + DoorCos(rad) * 2.0f + DoorSin(rad) * 0.4f;
        ty = vp.y - DoorSin(rad) * 2.0f + DoorCos(rad) * 0.4f;
        tz = vp.z;
        stopDist = 0.6f;
        hold = true;
    } else {
        // Prisoner guard: the NEAREST custody ped within 20 m
        // of the player (backup mechanics fix #3; FEATURES has
        // always said "guards your nearest prisoner"). The old
        // scan broke on the first live entry in slot order and
        // guarded only if THAT entry was in range — a nearer
        // prisoner in a later slot was never considered, and a
        // far first entry vetoed nearer ones entirely. Now the
        // whole array is scanned and the smallest 2D distance
        // wins; the eligible set and the 20 m bound are exactly
        // the old ones. Strict < keeps the earliest slot on an
        // exact tie — the old pick. The pick re-runs on every
        // supervision beat, as the old scan did; posted
        // prisoners do not move, so the pick is stable while
        // the player stands still, and the re-task deadband
        // below (stopDist + 1.2 m around the current target)
        // absorbs target changes between two prisoners standing
        // close together instead of flapping the guard post.
        Ped guardPed = 0;
        float guardD2 = 20.0f * 20.0f;
        for (int32_t i = 0; i < kCustodyCap; ++i) {
            Ped cp = g_custody[i].ped;
            if (g_custody[i].state == kCustFree || !cp ||
                !ENTITY::DOES_ENTITY_EXIST(cp))
                continue;
            Vector3 cp2 = ENTITY::GET_ENTITY_COORDS(cp, true);
            const float dx = cp2.x - pp.x, dy = cp2.y - pp.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 < guardD2) {
                guardD2 = d2;
                guardPed = cp;
                tx = cp2.x + 1.2f;
                ty = cp2.y;
                tz = cp2.z;
            }
        }
        if (guardPed) {
            stopDist = 0.5f;
            hold = true;
            if (g_cun.turnFace)
                TASK::TASK_TURN_PED_TO_FACE_ENTITY(p, guardPed, 500);
        }
    }
    g_bk.partnerGuarding = hold;
    const float dx = tx - mp.x, dy = ty - mp.y;
    const float d2 = dx * dx + dy * dy;
    if (d2 > (stopDist + 1.2f) * (stopDist + 1.2f)) {
        ProbeBackupNatives();
        if (g_bkn.goStraight)
            TASK::TASK_GO_STRAIGHT_TO_COORD(
                p, MakeVec(tx, ty, tz), d2 > 100.0f ? 2.0f : 1.0f, -1,
                0.0f, stopDist);
    } else if (hold) {
        ProbeBackupNatives();
        if (g_bkn.guard)
            TASK::TASK_GUARD_CURRENT_POSITION(p, 25.0f, 5.0f, true);
    }
}

// --- Felony stop (patch B5) -------------------------------------------
// Units already on scene walk to gunpoint positions around the
// suspect car; occupants are ordered out ONE AT A TIME (driver
// first), each into the Custody pipeline by the player's own
// arrest. Auto-dispatch for felony stops is 0 (PR's
// FelonyStopAutoDispatchUnits) — nobody rolls unless called.
void BackupFelonyPoint(Vehicle veh, float ox, float oy, Vector3& out) {
    Vector3 vp = ENTITY::GET_ENTITY_COORDS(veh, true);
    const float vh = ENTITY::GET_ENTITY_HEADING(veh);
    const float rad = vh * 0.017453292f;
    out = MakeVec(vp.x + DoorCos(rad) * ox + DoorSin(rad) * oy,
                  vp.y - DoorSin(rad) * ox + DoorCos(rad) * oy, vp.z);
}
constexpr int32_t kBkFelonyOccTimeoutMs = 15000; // B-04: how
    // long stage 1 waits on one seated occupant (the boxing
    // stage is 4 s, the K9 caps are 12 s — 15 s leaves a
    // complying occupant ample time to exit and still bounds
    // the stall)
bool BackupFelonyStart() {
    if (g_bk.felonyActive) return false;
    if (!StopActive() || g_stop.phase != 2 || g_stop.orderedOut ||
        !g_stop.veh || !g_stop.driver)
        return false;
    Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_stop.veh, -1, false);
    if (drv != g_stop.driver) return false; // driver must be seated
    g_bk.felonyVeh = g_stop.veh;
    g_bk.felonyOccCount = 0;
    const int32_t seats[4] = {-1, 0, 1, 2};
    for (int32_t s = 0; s < 4; ++s) {
        Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_stop.veh,
                                                  seats[s], false);
        if (occ) g_bk.felonyOcc[g_bk.felonyOccCount++] = occ;
    }
    if (g_bk.felonyOccCount == 0) return false;
    for (int32_t s = 0; s < 4; ++s) g_bk.felonyOccDue[s] = 0;
    g_bk.felonyCur = 0;
    g_bk.felonyStage = 0;
    g_bk.felonyAt = MISC::GET_GAME_TIMER() + 4000;
    g_bk.felonyActive = true;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        BackupUnit& u = g_bk.units[i];
        g_bk.felonyMoved[i] =
            u.used && u.state == kBkOnScene &&
            BackupTypeFlag(u.type, 2); // felony_stop capability
        if (g_bk.felonyMoved[i]) {
            u.guardA = false;
            u.guardB = false;
        }
    }
    Notify("Felony stop: units taking positions - occupants will "
           "be called out one at a time");
    BackupLog("felony", g_bk.felonyOccCount, 0);
    return true;
}
void BackupFelonyEnd(bool complete) {
    if (!g_bk.felonyActive) return;
    g_bk.felonyActive = false;
    g_bk.felonyStage = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (g_bk.felonyMoved[i]) {
            g_bk.units[i].guardA = false;
            g_bk.units[i].guardB = false;
            g_bk.felonyMoved[i] = false;
        }
    }
    if (complete)
        Notify("Felony stop complete - all occupants in custody");
    BackupLog("felonyend", complete ? 1 : 0, 0);
}
void BackupFelonyTick(Ped playerPed, int32_t now) {
    if (!g_bk.felonyActive) return;
    if (!StopActive() || g_stop.phase != 2 ||
        g_stop.veh != g_bk.felonyVeh) {
        BackupFelonyEnd(false);
        return;
    }
    Vehicle veh = g_bk.felonyVeh;
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) {
        BackupFelonyEnd(false);
        return;
    }
    if (ENTITY::GET_ENTITY_SPEED(veh) > 3.0f) {
        Notify("Felony stop: suspect vehicle moving - procedure "
               "aborted");
        BackupFelonyEnd(false);
        return;
    }
    // Gunpoint positions for the moved units' officers.
    static const float kBox[4][2] = {{-2.6f, 2.8f}, {2.6f, 2.8f},
                                     {-2.6f, -3.4f}, {2.6f, -3.4f}};
    int32_t boxIdx = 0;
    ProbeBackupNatives();
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (!g_bk.felonyMoved[i]) continue;
        BackupUnit& u = g_bk.units[i];
        for (int32_t c = 0; c < 4; ++c) {
            Ped p = BackupUnitOfficer(u, c);
            if (!p || !ENTITY::DOES_ENTITY_EXIST(p) ||
                ENTITY::IS_ENTITY_DEAD(p, false))
                continue;
            if (PED::IS_PED_IN_ANY_VEHICLE(p, false)) continue;
            Vector3 pt;
            BackupFelonyPoint(veh, kBox[boxIdx & 3][0],
                              kBox[boxIdx & 3][1], pt);
            ++boxIdx;
            Vector3 mp = ENTITY::GET_ENTITY_COORDS(p, true);
            const float dx = pt.x - mp.x, dy = pt.y - mp.y;
            if (dx * dx + dy * dy > 1.5f * 1.5f) {
                if (g_bkn.goStraight)
                    TASK::TASK_GO_STRAIGHT_TO_COORD(p, pt, 1.0f, -1,
                                                    0.0f, 0.5f);
            } else if (g_bkn.aimGun && g_stop.driver) {
                TASK::TASK_AIM_GUN_AT_ENTITY(p, g_stop.driver, 1000,
                                             false);
            }
        }
    }
    if (g_bk.felonyStage == 0) {
        if (now >= g_bk.felonyAt) {
            g_bk.felonyStage = 1;
            g_bk.felonyAt = 0; // 0 = current occupant not yet ordered
        }
        return;
    }
    // Stage 1: one occupant at a time.
    if (g_bk.felonyCur >= g_bk.felonyOccCount) {
        BackupFelonyEnd(true);
        return;
    }
    Ped occ = g_bk.felonyOcc[g_bk.felonyCur];
    if (!occ || !ENTITY::DOES_ENTITY_EXIST(occ) ||
        ENTITY::IS_ENTITY_DEAD(occ, false)) {
        ++g_bk.felonyCur;
        g_bk.felonyAt = 0;
        return;
    }
    if (CustodyHasEntry(occ)) {
        Notify("Felony stop: occupant secured");
        ++g_bk.felonyCur;
        g_bk.felonyAt = 0;
        return;
    }
    if (g_cun.fleeing && PED::IS_PED_FLEEING(occ)) {
        Notify("Felony stop: occupant fled");
        ++g_bk.felonyCur;
        g_bk.felonyAt = 0;
        return;
    }
    if (PED::IS_PED_IN_ANY_VEHICLE(occ, false)) {
        if (g_bk.felonyAt == 0) {
            if (g_sn.leaveVeh) TASK::TASK_LEAVE_VEHICLE(occ, veh, 0);
            if (occ == g_stop.driver) g_stop.orderedOut = true;
            g_bk.felonyAt = now;
            g_bk.felonyOccDue[g_bk.felonyCur] =
                now + kBkFelonyOccTimeoutMs;
            Notify("Felony stop: occupant - out of the vehicle, "
                   "hands up, walk back");
        } else if (now >= g_bk.felonyOccDue[g_bk.felonyCur]) {
            // B-04 backstop: he was ordered out and never
            // exited (blocked door, task refusal — or the
            // leaveVeh probe is down, so no task was ever
            // issued; felonyAt is stamped either way, so the
            // deadline runs in both cases). Advance exactly
            // like the dead / custody / fleeing paths above:
            // mark him processed and move to the next — no
            // custody claim, no warp, no new task to him; he
            // stays in the car under the normal stop. No
            // second leave task is issued first: felonyAt
            // doubles as the issued flag, so a re-issue would
            // need a second flag + deadline pair the machine
            // does not have — the backstop advances directly.
            Notify("Felony stop: occupant did not exit - "
                   "moving on");
            ++g_bk.felonyCur;
            g_bk.felonyAt = 0;
        }
        return;
    }
    // Out: walk back to the rear point, then hands up, held
    // for the arrest. The hands-up must be the LAST task this
    // pass issues him: it used to be issued FIRST and replaced
    // in the same pass by the go-straight / stand-still behind
    // it (both take the primary task slot), so the occupant
    // never actually raised his hands. Now the walk owns him
    // until he is at the point; in position the hands-up is
    // issued once and maintained by the custody build's
    // watchdog rule — re-issued only when GET_IS_TASK_ACTIVE
    // says it is gone — at the shipped 3,000 ms duration, so it
    // stands until the flow's next intended step tasks him:
    // the custody claim (the CustodyHasEntry return above), a
    // flee, or the procedure ending.
    Vector3 pt;
    BackupFelonyPoint(veh, 0.0f, -5.0f, pt);
    Vector3 mp = ENTITY::GET_ENTITY_COORDS(occ, true);
    const float dx = pt.x - mp.x, dy = pt.y - mp.y;
    if (dx * dx + dy * dy > 2.0f * 2.0f && g_bkn.goStraight)
        TASK::TASK_GO_STRAIGHT_TO_COORD(occ, pt, 1.0f, -1, 0.0f,
                                        0.5f);
    else if (g_cun.handsUp &&
             !(g_cun.taskActive &&
               TASK::GET_IS_TASK_ACTIVE(occ, kCodeTaskHandsUp)))
        TASK::TASK_HANDS_UP(occ, 3000, playerPed, -1, 0);
}

// --- K9 search + attack (patch B6) --------------------------------------
int32_t BackupK9UnitOnScene() {
    for (int32_t i = 0; i < kBkGroundCap; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (u.used && u.type == kBkK9 && u.state == kBkOnScene &&
            u.dog && ENTITY::DOES_ENTITY_EXIST(u.dog))
            return i;
    }
    return -1;
}
void BackupK9SearchStart() {
    const int32_t slot = BackupK9UnitOnScene();
    if (slot < 0) {
        Notify("K9: no dog on scene");
        return;
    }
    if (g_bk.k9Busy) {
        Notify("K9: dog is working");
        return;
    }
    Ped playerPed = 0;
    if (!PlayerReady(playerPed)) return;
    Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
    Ped subject = 0;
    Vehicle veh = 0;
    if (StopActive() && g_stop.phase == 2 && g_stop.orderedOut &&
        g_stop.driver && ENTITY::DOES_ENTITY_EXIST(g_stop.driver)) {
        Vector3 dp = ENTITY::GET_ENTITY_COORDS(g_stop.driver, true);
        const float dx = dp.x - pp.x, dy = dp.y - pp.y;
        if (dx * dx + dy * dy < 5.0f * 5.0f) subject = g_stop.driver;
    }
    if (!subject) {
        for (int32_t i = 0; i < kCustodyCap; ++i) {
            Ped cp = g_custody[i].ped;
            if (g_custody[i].state == kCustFree || !cp ||
                !ENTITY::DOES_ENTITY_EXIST(cp))
                continue;
            Vector3 cp2 = ENTITY::GET_ENTITY_COORDS(cp, true);
            const float dx = cp2.x - pp.x, dy = cp2.y - pp.y;
            if (dx * dx + dy * dy < 5.0f * 5.0f) {
                subject = cp;
                break;
            }
        }
    }
    if (!subject && StopActive() && g_stop.veh &&
        ENTITY::DOES_ENTITY_EXIST(g_stop.veh)) {
        Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_stop.veh, true);
        const float dx = vp.x - pp.x, dy = vp.y - pp.y;
        if (dx * dx + dy * dy < 6.0f * 6.0f) veh = g_stop.veh;
    }
    if (!subject && !veh) {
        Notify("K9: no subject in reach (stopped driver out, a "
               "prisoner, or the stop car)");
        return;
    }
    BackupUnit& u = g_bk.units[slot];
    // D-F08: request the SIT indication dict NOW, at search
    // start — the dog's approach to the target is the load
    // window, so by indication time the dict can actually read
    // loaded (requesting only at the indication frame could
    // never land in time). Probe-gated like every K9 native.
    ProbeBackupNatives();
    if (g_bkn.reqAnimDict)
        STREAMING::REQUEST_ANIM_DICT(
            "creatures@rottweiler@amb@world_dog_sitting@base");
    g_bk.k9Busy = true;
    g_bk.k9Dog = u.dog;
    g_bk.k9Subject = subject;
    g_bk.k9Veh = veh;
    g_bk.k9Stage = 0;
    g_bk.k9At = MISC::GET_GAME_TIMER() + 12000;
    g_bk.k9Found = false;
    g_bk.k9ArrestPending = false;
    Notify("K9: searching");
}
void BackupK9Tick(int32_t now) {
    // Follows + attacks run per K9 unit (inside BackupTick's
    // supervision beat); the search sequence runs here.
    if (!g_bk.k9Busy) return;
    Ped dog = g_bk.k9Dog;
    if (!dog || !ENTITY::DOES_ENTITY_EXIST(dog)) {
        g_bk.k9Busy = false;
        g_bk.k9ArrestPending = false;
        return;
    }
    Entity target = g_bk.k9Subject ? Entity(g_bk.k9Subject)
                                   : Entity(g_bk.k9Veh);
    if (!target || !ENTITY::DOES_ENTITY_EXIST(target)) {
        g_bk.k9Busy = false;
        g_bk.k9ArrestPending = false;
        return;
    }
    Vector3 tp = ENTITY::GET_ENTITY_COORDS(target, true);
    Vector3 dp = ENTITY::GET_ENTITY_COORDS(dog, true);
    const float dx = tp.x - dp.x, dy = tp.y - dp.y;
    const float d2 = dx * dx + dy * dy;
    if (g_bk.k9Stage == 0) {
        if (d2 < 2.0f * 2.0f) {
            // The indication roll: the SAME pools + odds as the
            // officer's own searches (frisk 25% / vehicle 20%),
            // so a dog find and a hand find agree by construction.
            // X-6 (extended scan, 2026-11-14): the agreement now
            // includes the searches' contraband seeding — the
            // subject's own persona (ped form) or the searched
            // car's driver (vehicle form) raises both odds to
            // the seeded rates (60% / 50%) when he carries.
            int32_t pedPct = kFriskFindPct, vehPct = kSearchFindPct;
            {
                Ped seedPed = g_bk.k9Subject;
                if (!seedPed && g_bk.k9Veh)
                    seedPed = VEHICLE::GET_PED_IN_VEHICLE_SEAT(
                        g_bk.k9Veh, -1, false);
                PersonaRec* sp = seedPed
                                     ? FindPersona(int32_t(seedPed))
                                     : nullptr;
                if (sp && sp->ready && sp->contraband != 0) {
                    pedPct = kFriskFindPctSeeded;
                    vehPct = kSearchFindPctSeeded;
                }
            }
            bool found = false;
            int32_t item = 0;
            if (g_bk.k9Subject) {
                if (g_sn.randomInt &&
                    MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < pedPct) {
                    found = true;
                    item = MISC::GET_RANDOM_INT_IN_RANGE(
                        0, kClPatDrawCount);
                }
                PushEvent(LxApi::EV_FRISK, int32_t(g_bk.k9Subject),
                          found ? 1 : 0);
            } else {
                if (g_sn.randomInt &&
                    MISC::GET_RANDOM_INT_IN_RANGE(0, 100) <
                        vehPct) {
                    found = true;
                    item = MISC::GET_RANDOM_INT_IN_RANGE(
                        0, kClVehDrawCount);
                }
                PushEvent(LxApi::EV_VEHICLE_SEARCH,
                          int32_t(g_bk.k9Veh), found ? 1 : 0);
            }
            g_bk.k9Found = found;
            StrBuf msg;
            if (found) {
                msg.Add("K9 indication: ");
                msg.Add(g_bk.k9Subject ? kClPatItems[item].name
                                       : kClVehItems[item].name);
                // Batch 2 (BF5, B-11): the vehicle form has no
                // seated arrest anywhere in the stop system —
                // the officer's own vehicle search records
                // the find the same way and leaves the arrest
                // to the ordinary verb — so the line says
                // what to do: order the driver out, then
                // arrest him with the normal verb. The ped
                // form files the arrest at the end of the
                // sit (stage 1 → 2, below).
                if (!g_bk.k9Subject && g_bk.k9Veh) {
                    const Ped drv =
                        VEHICLE::GET_PED_IN_VEHICLE_SEAT(
                            g_bk.k9Veh, -1, false);
                    if (drv)
                        msg.Add(" - order the driver out to "
                                "arrest");
                }
                // The indication itself: the dog SITS (PR's
                // default). First use of the clipset on this
                // port — if the dict never lands, he stands.
                ProbeBackupNatives();
                if (g_bkn.reqAnimDict && g_bkn.hasAnimDict &&
                    !STREAMING::HAS_ANIM_DICT_LOADED(
                        "creatures@rottweiler@amb@world_dog_"
                        "sitting@base"))
                    STREAMING::REQUEST_ANIM_DICT(
                        "creatures@rottweiler@amb@world_dog_"
                        "sitting@base");
                if (g_bkn.hasAnimDict && g_bkn.playAnim &&
                    STREAMING::HAS_ANIM_DICT_LOADED(
                        "creatures@rottweiler@amb@world_dog_"
                        "sitting@base")) {
                    TASK::TASK_PLAY_ANIM(
                        dog,
                        "creatures@rottweiler@amb@world_dog_"
                        "sitting@base",
                        "base", 8.0f, -8.0f, 4000, 0, 0.0f, false, 0,
                        false);
                } else if (g_sn.standStill) {
                    TASK::TASK_STAND_STILL(dog, 4000);
                }
            } else {
                msg.Add("K9: no indication");
            }
            Notify(msg.buf);
            g_bk.k9Stage = 1;
            g_bk.k9At = now + 4000;
        } else {
            if (g_cun.goToEnt)
                TASK::TASK_GO_TO_ENTITY(dog, target, -1, 1.2f, 2.0f,
                                        2.0f, 0);
            if (now > g_bk.k9At) { // never arrived: call it off
                g_bk.k9Busy = false;
                g_bk.k9ArrestPending = false;
                Notify("K9: search called off");
            }
        }
    } else if (g_bk.k9Stage == 1) {
        if (now >= g_bk.k9At) {
            // Batch 2 (BF5, B-11): the sit is over — a ped
            // find files the stop-side arrest now. A
            // retryable refusal (officer out of verb range,
            // custody table full) arms the return-leg
            // retry; the find itself already stands
            // recorded (indication line + EV_FRISK), and a
            // no-find stays informational, as before.
            if (g_bk.k9Found && g_bk.k9Subject) {
                const int32_t r = CustodyArrestContraband(
                    g_bk.k9Subject, true);
                if (r < 0) g_bk.k9ArrestPending = true;
            }
            g_bk.k9Stage = 2;
            g_bk.k9At = now + 6000;
        }
    } else {
        // Returning to his officer.
        const int32_t slot = BackupK9UnitOnScene();
        Ped officer = slot >= 0 ? g_bk.units[slot].driver : 0;
        if (officer && ENTITY::DOES_ENTITY_EXIST(officer)) {
            Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
            const float ox = op.x - dp.x, oy = op.y - dp.y;
            if (ox * ox + oy * oy < 2.0f * 2.0f || now > g_bk.k9At) {
                g_bk.k9Busy = false;
                g_bk.k9ArrestPending = false;
            } else {
                // Batch 2 (BF5, B-11): the return-leg retry
                // — the officer walking up inside this
                // window still lands the arrest; a terminal
                // refusal ends the retry, and the pending
                // flag dies with the search either way.
                if (g_bk.k9ArrestPending) {
                    const Ped subj = g_bk.k9Subject;
                    if (!subj || !ENTITY::DOES_ENTITY_EXIST(subj) ||
                        ENTITY::IS_ENTITY_DEAD(subj, false)) {
                        g_bk.k9ArrestPending = false;
                    } else if (CustodyArrestContraband(subj,
                                                        false) >= 0) {
                        g_bk.k9ArrestPending = false;
                    }
                }
                if (g_cun.goToEnt) {
                    TASK::TASK_GO_TO_ENTITY(dog, officer, -1, 1.0f,
                                            2.0f, 2.0f, 0);
                }
            }
        } else {
            g_bk.k9Busy = false;
            g_bk.k9ArrestPending = false;
        }
    }
}
// Per-beat dog work for a unit on scene: heel at the officer,
// attack ONLY a fleeing or hostile ped (patch B6).
void BackupK9UnitBeat(BackupUnit& u, Ped playerPed, int32_t now) {
    Ped dog = u.dog;
    if (!dog || !ENTITY::DOES_ENTITY_EXIST(dog) ||
        ENTITY::IS_ENTITY_DEAD(dog, false))
        return;
    if (g_bk.k9Busy && g_bk.k9Dog == dog) return; // searching
    ProbeBackupNatives();
    if (g_bkn.inCombat && PED::IS_PED_IN_COMBAT(dog, 0)) return;
    Vector3 dp = ENTITY::GET_ENTITY_COORDS(dog, true);
    // Attack candidates: custody peds fleeing, callout hostiles.
    Ped target = 0;
    if (g_cun.fleeing) {
        for (int32_t i = 0; i < kCustodyCap; ++i) {
            Ped cp = g_custody[i].ped;
            if (g_custody[i].state == kCustFree || !cp ||
                !ENTITY::DOES_ENTITY_EXIST(cp) ||
                ENTITY::IS_ENTITY_DEAD(cp, false))
                continue;
            if (!PED::IS_PED_FLEEING(cp)) continue;
            Vector3 cp2 = ENTITY::GET_ENTITY_COORDS(cp, true);
            const float dx = cp2.x - dp.x, dy = cp2.y - dp.y;
            if (dx * dx + dy * dy < 20.0f * 20.0f) {
                target = cp;
                break;
            }
        }
    }
    if (!target && g_bkn.inCombat && g_con.combat) {
        for (int32_t r = 1; r <= 7; ++r) {
            Ped sp = CalloutRolePed(r);
            if (!sp || !ENTITY::DOES_ENTITY_EXIST(sp) ||
                ENTITY::IS_ENTITY_DEAD(sp, false))
                continue;
            if (!PED::IS_PED_IN_COMBAT(sp, playerPed)) continue;
            Vector3 sp2 = ENTITY::GET_ENTITY_COORDS(sp, true);
            const float dx = sp2.x - dp.x, dy = sp2.y - dp.y;
            if (dx * dx + dy * dy < 20.0f * 20.0f) {
                target = sp;
                break;
            }
        }
    }
    if (target) {
        TASK::TASK_COMBAT_PED(dog, target, 0, 16);
        return;
    }
    // Heel: stay at the officer's side.
    Ped officer = u.driver;
    if (officer && ENTITY::DOES_ENTITY_EXIST(officer) &&
        !PED::IS_PED_IN_ANY_VEHICLE(officer, false)) {
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        const float dx = op.x - dp.x, dy = op.y - dp.y;
        if (dx * dx + dy * dy > 3.5f * 3.5f && g_cun.goToEnt)
            TASK::TASK_GO_TO_ENTITY(dog, officer, -1, 1.0f, 2.0f,
                                    2.0f, 0);
    }
    (void)now;
}

// --- Packages (patch B2) ----------------------------------------------
// Static tables, cap-bound like everything else: a package fills
// the registry until the cap answers no.
void BackupRequestPackage(bool panic) {
    if (panic) {
        // PR PanicBackupUnits: LocalPatrol x3 + StatePatrol x2,
        // Code 3. Five requests into a four-slot ground cap: the
        // fifth hears the cap line (B2: packages stay cap-bound).
        static const int32_t kPanic[5] = {kBkLocalPatrol,
                                          kBkLocalPatrol,
                                          kBkLocalPatrol,
                                          kBkStatePatrol,
                                          kBkStatePatrol};
        // Count actual dispatches (D-F04): the success line
        // and the log report what really rolled — with the
        // cap full the per-request named denials already
        // told the story and no success line posts.
        int32_t sent = 0;
        for (int32_t i = 0; i < 5; ++i)
            if (BackupRequestUnit(kPanic[i], 3, false) >= 0)
                ++sent;
        if (sent > 0)
            Notify("Backup: PANIC - all available units rolling");
        BackupLog("panic", sent, 0);
    } else {
        // PR GroupBackupUnits: Ambulance + LocalPatrol, Code 3
        // response. The ambulance rides the service pattern
        // (quiet, B8) — the patrol car brings the code.
        // Count actual dispatches (G-14 I-C, the D-F04 rule
        // the panic branch above follows): the log reports
        // what really rolled, not the requested constant 2.
        int32_t sent = 0;
        if (BackupRequestUnit(kBkAmbulance, 1, false) >= 0)
            ++sent;
        if (BackupRequestUnit(kBkLocalPatrol, 3, false) >= 0)
            ++sent;
        BackupLog("group", sent, 0);
    }
}

// --- Auto-panic (Deadly Weapons prep section 1) -------------------------
// The automatic sibling of the manual Panic row: the player takes
// gunfire damage and dispatch answers with no menu interaction.
// It rides THIS pipeline (BackupRequestUnit) end to end, so its
// units are ordinary registry units afterwards — counted,
// dismissable, torn down by the same paths.
//
// Detection (all three natives verified in dev_ng AND the host
// native-index, and probe-gated as a set: a missed probe means
// the trigger never arms — fail closed):
//   * a 250 ms vitals poll on the supervision beat — health +
//     armour sampled; a DROP is a candidate event;
//   * attribution by PED::GET_TIME_PED_DAMAGED_BY_WEAPON over
//     the ported table (src/dw_tables.h): the freshest per-
//     weapon timestamp newer than the consumed mark names the
//     weapon; a PanicIgnore weapon (resolved per hash, OR over
//     duplicate rows) swallows the event silently;
//   * no table weapon fresh -> the cause is tested with
//     WEAPON::HAS_PED_BEEN_DAMAGED_BY_WEAPON(ped, 0, 0): an
//     unlisted weapon still counts (DW's table is a subset of
//     the game's guns); no weapon record at all -> not gunfire
//     (a fall, a fire, a ram), no dispatch;
//   * WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE wipes the record at
//     arm time (nothing from before the shift can attribute)
//     and after every processed event (no stale re-fires).
// Cooldown: 120 s between dispatches (the INI's PanicCooldown),
// started by the call going out — even if the cap eats it.
// Escalation: units already ON SCENE when a fresh trigger lands
// -> one unit of the next enabled tier above the heaviest tier
// present, instead of the configured packages again.
constexpr int32_t kPanicCooldownMs = 120000;
constexpr int32_t kPanicNone = 0;
constexpr int32_t kPanicIgnored = 1;
constexpr int32_t kPanicCooldown = 2;
constexpr int32_t kPanicBase = 3;
constexpr int32_t kPanicEscalate = 4;
// A hash's PanicIgnore, resolved over the whole table (DW's own
// data lists the flare hash twice with conflicting flags — the
// harmless reading wins).
bool PanicHashIgnored(uint32_t hash) {
    for (int32_t i = 0; i < kDwWeaponCount; ++i)
        if (kDwWeapons[i].hash == hash && kDwWeapons[i].panicIgnore)
            return true;
    return false;
}
// Response tier of a registry unit type (patrol family 0, SWAT
// 1, NOOSE 2; services are not tiers and never escalate).
int32_t PanicTierOfUnit(int32_t type) {
    switch (type) {
        case kBkLocalSWAT: return 1;
        case kBkNooseSWAT: return 2;
        case kBkNooseAir: return 2;
        case kBkAmbulance: return -1;
        case kBkFiretruck: return -1;
        case kBkCoroner: return -1;
        default: return 0; // patrol, state, K9, bike, local air
    }
}
int32_t PanicUnitForTier(int32_t tier) {
    if (tier >= 2) return kBkNooseSWAT;
    if (tier == 1) return kBkLocalSWAT;
    return kBkLocalPatrol;
}
// The lowest enabled tier strictly above the heaviest present;
// failing that, the highest enabled tier (reinforcement). -1
// when no package is enabled at all.
int32_t PanicEscalationTier(int32_t enabledMask,
                             int32_t highestOnSceneTier) {
    for (int32_t t = highestOnSceneTier + 1; t <= 2; ++t)
        if (enabledMask & (1 << t)) return t;
    for (int32_t t = 2; t >= 0; --t)
        if (enabledMask & (1 << t)) return t;
    return -1;
}
// The trigger decision, pure (the PHASE10 dry run drives this
// exact function). attrHash == 0 means no table weapon was
// fresh; anyWeapon is the unlisted-weapon fallback's answer.
int32_t PanicDecide(bool enabled, bool inCooldown, uint32_t attrHash,
                    bool anyWeapon, int32_t enabledMask, bool onScene,
                    int32_t highestOnSceneTier, int32_t& escTier) {
    escTier = -1;
    if (!enabled) return kPanicNone;
    if (attrHash != 0 && PanicHashIgnored(attrHash))
        return kPanicIgnored;
    if (attrHash == 0 && !anyWeapon) return kPanicNone;
    if (inCooldown) return kPanicCooldown;
    if (onScene) {
        escTier = PanicEscalationTier(enabledMask, highestOnSceneTier);
        return escTier >= 0 ? kPanicEscalate : kPanicNone;
    }
    return enabledMask != 0 ? kPanicBase : kPanicNone;
}
void BackupAutoPanicDispatch(int32_t kind, int32_t escTier) {
    const BackupStoreData& s = g_backupStore->data;
    if (kind == kPanicEscalate) {
        // Count the actual dispatch (D-F04), mirroring the
        // base branch's sent counting below: the escalation
        // line and log post only when a unit really rolled;
        // a refused request already posted its named denial.
        const int32_t sent =
            BackupRequestUnit(PanicUnitForTier(escTier), 3, false) >= 0
                ? 1
                : 0;
        if (sent > 0) {
            Notify("Dispatch: AUTO-PANIC - escalating, heavier units "
                   "rolling");
            BackupLog("autopanic", 1, escTier);
        }
        return;
    }
    // Base packages (INI defaults: patrol only; multiple may be
    // enabled and all roll). Patrol package = LocalPatrol x2
    // Code 3; SWAT / NOOSE packages = one heavy unit each.
    int32_t sent = 0;
    if (s.pkgPatrol) {
        if (BackupRequestUnit(kBkLocalPatrol, 3, false) >= 0) ++sent;
        if (BackupRequestUnit(kBkLocalPatrol, 3, false) >= 0) ++sent;
    }
    if (s.pkgSwat &&
        BackupRequestUnit(kBkLocalSWAT, 3, false) >= 0)
        ++sent;
    if (s.pkgNoose &&
        BackupRequestUnit(kBkNooseSWAT, 3, false) >= 0)
        ++sent;
    // G-14 I-C (residual of a D-F04-fixed site): the base
    // feed line gates on sent > 0 like the escalation branch
    // above — it used to post even when every request was
    // denied and nothing rolled.
    if (sent > 0)
        Notify("Dispatch: AUTO-PANIC - officer under fire, backup rolling");
    BackupLog("autopanic", 0, sent);
}
void BackupAutoPanicTick(Ped ped, int32_t now) {
    const bool probesOk = g_bkn.dmgBy && g_bkn.dmgTime &&
                          g_bkn.dmgClear && g_backupStore != nullptr;
    if (!probesOk) {
        g_bk.panicArmed = false;
        return;
    }
    const int32_t vitals =
        ENTITY::GET_ENTITY_HEALTH(ped) + PED::GET_PED_ARMOUR(ped);
    if (!g_bk.panicArmed) {
        // Arm: wipe the ped's historic weapon-damage record so
        // nothing from before this shift can attribute, then
        // take the baselines in the native's own clock.
        WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE(ped);
        int32_t consumed = 0;
        for (int32_t i = 0; i < kDwWeaponCount; ++i) {
            const int32_t t = PED::GET_TIME_PED_DAMAGED_BY_WEAPON(
                ped, kDwWeapons[i].hash);
            if (t > consumed) consumed = t;
        }
        g_bk.panicConsumed = consumed;
        g_bk.panicVitals = vitals;
        g_bk.panicArmed = true;
        return;
    }
    if (vitals >= g_bk.panicVitals) {
        g_bk.panicVitals = vitals;
        return;
    }
    g_bk.panicVitals = vitals;
    // Attribution: the freshest table timestamp wins the event.
    uint32_t attrHash = 0;
    int32_t bestT = g_bk.panicConsumed;
    for (int32_t i = 0; i < kDwWeaponCount; ++i) {
        const int32_t t = PED::GET_TIME_PED_DAMAGED_BY_WEAPON(
            ped, kDwWeapons[i].hash);
        if (t > bestT) {
            bestT = t;
            attrHash = kDwWeapons[i].hash;
        }
    }
    bool anyWeapon = false;
    if (attrHash == 0)
        anyWeapon = WEAPON::HAS_PED_BEEN_DAMAGED_BY_WEAPON(ped, 0, 0);
    if (bestT > g_bk.panicConsumed) g_bk.panicConsumed = bestT;
    WEAPON::CLEAR_PED_LAST_WEAPON_DAMAGE(ped);
    // Scene state for the escalation rule (combat-capable units
    // only; services never escalate the math).
    bool onScene = false;
    int32_t highestTier = -1;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (!u.used) continue;
        if (u.state != kBkOnScene && u.state != kBkAirborne)
            continue;
        const int32_t tier = PanicTierOfUnit(u.type);
        if (tier < 0) continue;
        onScene = true;
        if (tier > highestTier) highestTier = tier;
    }
    const BackupStoreData& s = g_backupStore->data;
    const int32_t mask = (s.pkgPatrol ? 1 : 0) | (s.pkgSwat ? 2 : 0) |
                         (s.pkgNoose ? 4 : 0);
    const bool inCooldown =
        g_bk.panicLastAt != 0 &&
        now - g_bk.panicLastAt < kPanicCooldownMs;
    int32_t escTier = -1;
    const int32_t kind =
        PanicDecide(s.autoPanic != 0, inCooldown, attrHash, anyWeapon,
                    mask, onScene, highestTier, escTier);
    if (kind == kPanicIgnored) {
        BackupLog("autopanic-ign",
                  int32_t(attrHash & 0x7fffffffu), 0);
        return;
    }
    if (kind != kPanicBase && kind != kPanicEscalate) return;
    g_bk.panicLastAt = now;
    BackupAutoPanicDispatch(kind, escTier);
}

// --- The pursuit seam ---------------------------------------------------
// ONLY the Pursuit build drives this. Page 2 + the join logic
// below read it; nothing in this build sets it true.
void BackupSetPursuit(bool active, Ped suspectPed, Vehicle suspectVeh,
                      bool escalated) {
    const int32_t now = MISC::GET_GAME_TIMER();
    if (active && !g_bk.pursuitActive) {
        g_bk.pursuitSince = now;
        g_bk.nextJoinAt = now + CalloutRand(15000, 20000);
    }
    g_bk.pursuitActive = active;
    g_bk.pursuitPed = suspectPed;
    g_bk.pursuitVeh = suspectVeh;
    g_bk.pursuitEscalated = escalated;
    if (!active) {
        g_bk.pursuitPed = 0;
        g_bk.pursuitVeh = 0;
        g_bk.pursuitEscalated = false;
        // The tactic rests at Safe between pursuits (PC's
        // static likewise starts Safe); the next pursuit's
        // first beat re-evaluates it before any unit reads it.
        g_bkTactic = kTacticSafe;
    }
}
bool BackupPursuitActive() { return g_bk.pursuitActive; }
void BackupPursuitJoinTick(int32_t now) {
    if (!g_bk.pursuitActive) return;
    if (now >= g_bk.nextJoinAt) {
        int32_t joined = 0;
        for (int32_t i = 0; i < kBkGroundCap; ++i)
            if (g_bk.units[i].used && g_bk.units[i].pursuit) ++joined;
        if (joined < 3) {
            const bool hardcore =
                g_backupStore && g_backupStore->data.hardcore != 0;
            const int32_t type =
                hardcore ? (joined % 2 == 0 ? kBkLocalSWAT
                                            : kBkNooseSWAT)
                         : kBkLocalPatrol;
            if (BackupRequestUnit(type, 3, true) >= 0)
                g_bk.nextJoinAt = now + CalloutRand(15000, 20000);
            else
                g_bk.nextJoinAt = now + 8000;
        } else {
            g_bk.nextJoinAt = now + 8000;
        }
    }
    // Air joins on escalation (sustained pursuit / shots fired —
    // the Pursuit build raises the flag), once per pursuit.
    if (g_bk.pursuitEscalated &&
        g_bk.airJoinFor != g_bk.pursuitSince &&
        BackupFindSlot(g_bk.units, kBkLocalAir) >= 0) {
        if (BackupRequestUnit(kBkLocalAir, 3, true) >= 0)
            g_bk.airJoinFor = g_bk.pursuitSince;
    }
}

// --- Auto-dispatch (prep section 5; ResponseBackup's shape) --------------
// Mapping by callout ARCHETYPE: A7 robbery -> Patrol x1 Code 3,
// A2 armed threat -> Patrol x2 Code 3, everything else nothing.
// Tier B (B4): the suggestion keys off the call's CORRECTED
// dispatch code — a Code 2 call never earns a Code 3 suggestion
// (Open Carry, Code 2 and possibly lawful, was drawing two
// Code 3 patrols on the old arch-only rule).
int32_t BackupAutoCountForArch(int32_t arch, int32_t code) {
    if (code < 3) return 0;
    if (arch == kCoArchA7) return 1;
    if (arch == kCoArchA2) return 2;
    return 0;
}
// Returns the number of units actually dispatched (G-14
// I-C): the helper used to discard every request result, so
// its consumers logged — and announced — the requested
// count whether or not anything rolled.
int32_t BackupDispatchUnits(int32_t count) {
    int32_t sent = 0;
    for (int32_t i = 0; i < count; ++i)
        if (BackupRequestUnit(kBkLocalPatrol, 3, false) >= 0)
            ++sent;
    return sent;
}
void BackupOnCalloutAccepted(int32_t arch, int32_t code) {
    const int32_t count = BackupAutoCountForArch(arch, code);
    if (count <= 0) return;
    if (g_backupStore && g_backupStore->data.autoDispatch != 0) {
        // The feed line follows the requests now and posts
        // only when at least one unit really rolled (G-14
        // I-C); a full registry hears only the per-request
        // named denials, exactly as the panic package leaves
        // it. The log takes the actual count.
        const int32_t sent = BackupDispatchUnits(count);
        if (sent > 0)
            Notify("Dispatch: backup rolling (auto-dispatch)");
        BackupLog("autodispatch", arch, sent);
    } else {
        g_bk.suggLive = true;
        g_bk.suggArch = arch;
        g_bk.suggCount = count;
        g_bk.suggAt = MISC::GET_GAME_TIMER() + 30000;
    }
}
// --- Tier 3 callout packages --------------------------------
// The Tier 3 descriptors (indices 83-91, tier field 4) are
// ABOUT backup: on accept each dispatches a real package of
// registry units ANCHORED AT THE SCENE (the
// BackupRequestUnitAt pipeline the EMS response rides), in
// place of the generic arch/code mapping above — that mapping
// is untouched and still serves every other descriptor. The
// package table is pure data (unit type + response code per
// unit), exercised native-free by BackupMatrixSelfTest.
struct BkT3Unit { int32_t type; int32_t code; };
int32_t BackupTier3Package(int32_t descIdx, BkT3Unit* out,
                           int32_t cap) {
    static const BkT3Unit kPkgs[9][2] = {
        {{kBkLocalPatrol, 2}, {0, 0}},            // 83 Traffic Stop Backup
        {{kBkLocalPatrol, 3}, {0, 0}},            // 84 Traffic Stop Backup 2
        {{kBkLocalPatrol, 3}, {kBkLocalPatrol, 3}}, // 85 Traffic Stop Backup 3
        {{kBkStatePatrol, 3}, {kBkLocalPatrol, 2}}, // 86 Traffic Stop Backup Required
        {{kBkK9, 3}, {0, 0}},                     // 87 K9 Backup Required
        {{kBkLocalPatrol, 2}, {0, 0}},            // 88 Prison Transport
        {{kBkLocalPatrol, 2}, {0, 0}},            // 89 Ambulance Escort
        {{kBkLocalPatrol, 3}, {kBkLocalPatrol, 3}}, // 90 Injured Cop (+ EMS below)
        {{kBkLocalSWAT, 3}, {kBkLocalPatrol, 3}},   // 91 Officer Shootout
    };
    static const int32_t kCounts[9] = {1, 1, 2, 2, 1, 1, 1, 2, 2};
    const int32_t k = descIdx - 83;
    if (k < 0 || k > 8) return 0;
    const int32_t n = kCounts[k];
    for (int32_t i = 0; i < n && i < cap; ++i) out[i] = kPkgs[k][i];
    return n;
}
// The most recent Tier 3 dispatch's registry slots, so the
// callout tick can ask whether its backup has arrived. A slot
// re-used by a later, unrelated dispatch no longer matches on
// type + anchor and stops counting.
int32_t g_bkT3Slots[2] = {-1, -1};
int32_t g_bkT3Types[2] = {-1, -1};
float g_bkT3Ax = 0, g_bkT3Ay = 0;
int32_t BackupTier3Dispatch(int32_t descIdx, float ax, float ay,
                            float az, float ah, Ped officer) {
    BkT3Unit pkg[2];
    const int32_t n = BackupTier3Package(descIdx, pkg, 2);
    g_bkT3Slots[0] = g_bkT3Slots[1] = -1;
    g_bkT3Types[0] = g_bkT3Types[1] = -1;
    g_bkT3Ax = ax;
    g_bkT3Ay = ay;
    int32_t sent = 0;
    for (int32_t i = 0; i < n; ++i) {
        const int32_t slot = BackupRequestUnitAt(pkg[i].type,
                                                 pkg[i].code, ax,
                                                 ay, az, ah);
        if (slot >= 0) {
            if (sent < 2) {
                g_bkT3Slots[sent] = slot;
                g_bkT3Types[sent] = pkg[i].type;
            }
            ++sent;
        }
    }
    // Injured Cop: the medical half of the response is a real
    // EMS incident at the scene (the shipped EmsStartAt seam);
    // its patient scan runs when the ambulance arrives, by
    // which time the scene's injured officer exists.
    if (descIdx == 90 && officer)
        EmsStartAt(ax, ay, az, ah, officer);
    BackupLog("tier3", descIdx, sent);
    return sent;
}
bool BackupTier3Arrived() {
    for (int32_t i = 0; i < 2; ++i) {
        const int32_t slot = g_bkT3Slots[i];
        if (slot < 0 || slot >= kBkSlotCount) continue;
        const BackupUnit& u = g_bk.units[slot];
        if (!u.used || u.type != g_bkT3Types[i]) continue;
        if (u.ax != g_bkT3Ax || u.ay != g_bkT3Ay) continue;
        if (u.state == kBkOnScene || u.state == kBkAirborne)
            return true;
    }
    return false;
}
bool BackupSuggestionLive() {
    return g_bk.suggLive &&
           MISC::GET_GAME_TIMER() <= g_bk.suggAt;
}
void BackupSuggestionText(StrBuf& out) {
    out.Add("Patrol Code 3 x");
    out.Num(g_bk.suggCount);
}
void BackupSuggestionAccept() {
    if (!BackupSuggestionLive()) return;
    const int32_t count = g_bk.suggCount;
    g_bk.suggLive = false;
    // The log takes the actual dispatched count (G-14 I-C);
    // the suggestion text itself stays the pre-acceptance
    // request description it always was.
    const int32_t sent = BackupDispatchUnits(count);
    BackupLog("suggestion", g_bk.suggArch, sent);
}

// ============================================================
// Better EMS (docs/BETTER-EMS-PREP.md) — PNWParksFan's Better
// EMS 4.1b, mined from its INI + EMSUnits.xml, upgrading the
// Services EMS row from "ambulance arrives, patient vanishes"
// to a real medical response on the shared service pipeline:
//
//  - Composition: ambulance always; a firetruck first
//    responder joins by the INI's rules as the prep simplified
//    them (fire/explosion at the scene, an MVA, more than 2
//    patients, the fire unit closer by 400+) and is cleared en
//    route when the ambulance is on scene first with enough
//    medics for every patient. A second EMS call to the same
//    scene sends what was held back.
//  - Patients: injured or downed peds within 50 m of the
//    scene point (the INI's PatientRadius), found once when
//    the ambulance arrives and registered like every other
//    scene entity. Medics treat one patient each (worse
//    injuries longer); stabilized patients are loaded and
//    run to the nearest hospital; the dead are left for the
//    coroner service and its autopsy report (B7).
//  - The player is a patient below 90% health: treatment
//    restores health and armour to max (the INI [Player]
//    defaults) — the Deadly Weapons counterweight. This reads
//    current health only; no damage values are touched.
//  - Driving (INI [Response]): supervision runs the EMS
//    units on road-class bands (30 far / 18 / 12 dirt / 8
//    near scene); a speed-6 zone (TM machinery) rings the
//    scene while units work; the hospital run is 18, the
//    return 10, release at 200 m (DismissDistance).
//  - On completion an incident report posts (treated /
//    transported / deceased + the hospital) and writes to
//    Records: EV_EMS in the journal, each patient's durable
//    person record ensured + touched, a stations.txt line.
//  - Calls in: the Services EMS row (manual) and the
//    Dispatch suggestion after a callout / pursuit ends with
//    casualties (suggested, never forced — the
//    auto-dispatch doctrine).
//
// Rejected from the pack, per the prep: impatient / warp
// modes, scanner audio (the audio hold), and blocking the
// game's ambient dispatch.
// ============================================================
constexpr int32_t kEmsMaxPatients = 8;
constexpr float kEmsPatientRadius = 50.0f; // INI PatientRadius
constexpr float kEmsZoneRadius = 25.0f;    // the scene slow zone
constexpr float kEmsZoneSpeed = 6.0f;      // INI SceneSlowZoneSpeed
constexpr int32_t kEmsTickMs = 500;
constexpr int32_t kEmsRescanMs = 5000; // Batch 2 B-20: the
    // phase-1 re-scan beat (his decision — every 5 s, i.e.
    // every 10 beats at the 500 ms tick).
constexpr int32_t kEmsWorkTimeoutMs = 180000; // B-03: phase 1
    // (working) overall backstop — the same 180 s phase 0 caps
    // its responding leg with (an inline literal there)

// Hospital table (the prep's four; delivery points pinned
// from EMSUnits.xml's hospital stations; nearest wins).
struct EmsHospital {
    const char* name;
    float x, y, z;
};
static const EmsHospital kEmsHospitals[4] = {
    {"Mount Zonah Medical Center", -492.4791f, -339.4978f,
     34.10012f},
    {"Pillbox Hill Medical Center", 360.379f, -600.038f,
     28.38154f},
    {"Sandy Shores Medical Center", 1827.179f, 3694.178f,
     33.95454f},
    {"Paleto Bay Medical Center", -264.7242f, 6306.375f,
     32.15002f},
};
// Ambulance origins for the closer-by rule: every
// hospital-type station in EMSUnits.xml (the four above, plus
// Davis hospital and the airport station).
static const float kEmsAmbStations[6][2] = {
    {-492.4791f, -339.4978f}, {360.379f, -600.038f},
    {1827.179f, 3694.178f},   {-264.7242f, 6306.375f},
    {309.2173f, -1439.711f},  {-1088.922f, -2371.937f},
};
// Fire station points (EMSUnits.xml fire stations).
static const float kEmsFireStations[7][2] = {
    {-633.3445f, -77.22215f}, {1200.921f, -1468.053f},
    {208.9897f, -1647.438f},  {-1079.202f, -2377.652f},
    {-2104.883f, 2832.046f},  {-370.9041f, 6128.322f},
    {1695.222f, 3588.936f},
};
float EmsDist2D(float ax, float ay, float bx, float by) {
    const float dx = bx - ax, dy = by - ay;
    return DoorSqrt(dx * dx + dy * dy);
}
float EmsNearestOf(const float (*pts)[2], int32_t n, float x,
                   float y) {
    float best = 1.0e9f;
    for (int32_t i = 0; i < n; ++i) {
        const float d = EmsDist2D(x, y, pts[i][0], pts[i][1]);
        if (d < best) best = d;
    }
    return best;
}
int32_t EmsNearestHospital(float x, float y) {
    int32_t best = 0;
    float bd = 1.0e9f;
    for (int32_t i = 0; i < 4; ++i) {
        const float d = EmsDist2D(x, y, kEmsHospitals[i].x,
                                  kEmsHospitals[i].y);
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}
// F-2 (resolution audit): the nearest hospital point, exported
// for the Ambulance Escort callout's drive task — one hospital
// table, read by both the EMS machine and the callout.
void EmsNearestHospitalPoint(float x, float y, float& hx,
                             float& hy, float& hz) {
    const int32_t i = EmsNearestHospital(x, y);
    hx = kEmsHospitals[i].x;
    hy = kEmsHospitals[i].y;
    hz = kEmsHospitals[i].z;
}
// The first-responder decision (INI [Units], the prep's
// simplified triggers). Pure: the PHASE10 dry run drives it.
bool EmsComposeFire(bool fireNear, bool mva, int32_t patients,
                    float fireDist, float ambDist,
                    bool secondCall, bool heldBack) {
    if (secondCall) return heldBack;
    if (fireNear || mva) return true;
    if (patients > 2) return true; // ...IfMoreThanPatients = 2
    if (ambDist - fireDist >= 400.0f)
        return true; // SendFirstResponderIfCloserBy = 400
    return false;
}

// --- Patients -------------------------------------------------
constexpr int32_t kEmsClsTreat = 0, kEmsClsDead = 1;
constexpr int32_t kEmsPatWait = 0, kEmsPatTreat = 1,
                  kEmsPatLoad = 2, kEmsPatLoaded = 3,
                  kEmsPatDone = 4, kEmsPatLeft = 5;
struct EmsPatient {
    bool used;
    Ped ped;
    bool isPlayer;
    int32_t cls;   // kEmsCls*
    int32_t state; // kEmsPat*
    Ped medic;     // the treating medic (0 = unassigned)
    int32_t treatAt;
    int32_t loadAt; // loading watchdog
    bool treatAnim;  // Batch 2 B-17: the medic's kneel loop
                     // is playing on this patient
    int32_t personaSlot; // persona store slot (-1 = unlinked);
                         // the report resolves its seed
    Ped personaOwner;    // the ped personaSlot was ensured for
                         // (0 = never ensured); the report
                         // validates the slot against it. Kept
                         // separately because pat.ped is zeroed
                         // at the transport handoff (Gate C-EMS)
};
// Pure registry ops (the self-test drives these on a local
// array): registration refuses duplicates and overflow; a
// dead-class patient registers already resolved (left for
// the coroner).
int32_t EmsPatientRegister(EmsPatient* arr, Ped ped,
                           int32_t cls) {
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        if (arr[i].used && arr[i].ped == ped) return -1;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        if (arr[i].used) continue;
        EmsPatient& p = arr[i];
        p = EmsPatient{};
        p.used = true;
        p.ped = ped;
        p.personaSlot = -1;
        p.cls = cls;
        p.state = cls == kEmsClsDead ? kEmsPatLeft : kEmsPatWait;
        return i;
    }
    return -1;
}
int32_t EmsPatientsInState(const EmsPatient* arr,
                           int32_t state) {
    int32_t n = 0;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        if (arr[i].used && arr[i].state == state) ++n;
    return n;
}
bool EmsPatientsResolved(const EmsPatient* arr) {
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        if (!arr[i].used) continue;
        const int32_t s = arr[i].state;
        if (s != kEmsPatLoaded && s != kEmsPatDone &&
            s != kEmsPatLeft)
            return false;
    }
    return true;
}
// Batch 2 B-13: the ambulance's real capacity is two bunks
// (seats 1-2, the same seats EmsLoadPatient fills). The cap
// counts treatable non-player patients: the player is
// treated on scene and never loads, the dead never load.
// A third treatable patient is simply not registered — he
// is not deleted, not treated, not a patient.
constexpr int32_t kEmsLoadBunks = 2;
int32_t EmsTreatableCount(const EmsPatient* arr) {
    int32_t n = 0;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        if (arr[i].used && arr[i].cls == kEmsClsTreat &&
            !arr[i].isPlayer)
            ++n;
    return n;
}
// Batch 2 B-7: the coroner's cause table — PC's Coroner.cs
// determineCauseOfDeath, verbatim hash for hash. The cause
// hash comes from GET_PED_CAUSE_OF_DEATH; 0 (INVALID — the
// payphone script waits frames for the data) means no data.
// The blunt five are exactly PC's bluntForceObjects list;
// the 0x8B7333FB "bleeding out" value is PC's own literal
// (the duplicated branch is PC's, not ours). -1 = no data.
const char* const kEmsCoronerCause[10] = {
    "a collision with a vehicle", // vehicle impact
    "a fist fight",               // 0xA2719263
    "an animal's bite",           // 0xF9FBAEBE
    "a knife stab wound",         // 0x99B507EA
    "a high fall",                // 0xCDC174B0
    "a fire",                     // 0xDF8E89EB
    "an explosion",               // 0x2024F4E8
    "a wound bleeding out",       // 0x8B7333FB (PC literal)
    "a blunt force weapon",       // BAT / HAMMER / GOLFCLUB /
                                  // CROWBAR / NIGHTSTICK
    "a firearm",                  // everything else
};
int32_t EmsCoronerCauseIndex(uint32_t cause) {
    if (cause == 0) return -1;
    if (cause == 0x07FC7D7Au || cause == 0xA36D413Eu) return 0;
    if (cause == 0xA2719263u) return 1;
    if (cause == 0xF9FBAEBEu) return 2;
    if (cause == 0x99B507EAu) return 3;
    if (cause == 0xCDC174B0u) return 4;
    if (cause == 0xDF8E89EBu) return 5;
    if (cause == 0x2024F4E8u) return 6;
    if (cause == 0x8B7333FBu) return 7;
    if (cause == 0x958A4A8Fu || cause == 0x4E875F73u ||
        cause == 0x440E4788u || cause == 0x84BD7BFDu ||
        cause == 0x678B81B1u)
        return 8;
    return 9;
}

// --- State + probes -------------------------------------------
struct EmsState {
    bool active;
    int32_t serial;
    float ax, ay, az, ah; // the scene point
    int32_t phase; // 0 responding, 1 working, 2 (unused),
                   // 3 clearing / hospital run
    int32_t ambSlot;
    int32_t fireSlot;
    bool fireWanted;
    bool fireSent;
    bool fireCleared;
    bool escalated;
    bool scanned;
    EmsPatient patients[kEmsMaxPatients];
    int32_t treated;
    int32_t transported;
    int32_t deceased;
    int32_t hospital;
    bool zoneLive;
    int32_t zone;
    int32_t tickAt;
    int32_t phaseAt;
    Ped coronerBody; // handed to the coroner chain
    int32_t coronerSlot;
    int32_t coronerBodyAt;
    int32_t rescanAt;   // Batch 2 B-20: the next 5 s re-scan
                        // while phase 1 runs
    Object coronerBag;  // Batch 2 B-7: the body-bag prop
                        // (0 = none), deleted when the coroner
                        // hand-off clears
    // The Dispatch suggestion (casualty scenes).
    bool suggLive;
    int32_t suggAt;
    float suggX, suggY, suggZ;
};
EmsState g_ems;
int32_t g_emsSerial;

// Contact exclusion (the doctrine): a registered EMS patient
// is never a contact candidate — the incident owns him. (The
// medics themselves are Backup units; BackupPedOwned covers
// them.)
bool EmsPatientOwned(Ped ped) {
    if (!ped) return false;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        if (g_ems.patients[i].used && g_ems.patients[i].ped == ped)
            return true;
    return false;
}

// The incident-ownership gate, pure over a registry array
// (the BackupFindSlot pattern: the runtime passes g_bk.units
// + the live incident serial; the self-test dry run passes a
// local array). A unit belongs to an incident only while it
// is used, EMS-flagged, in the asked role, and still stamped
// with that incident's serial — the serial EmsStartAt /
// EmsSendFire wrote at dispatch. A unit freed and
// re-dispatched since (any other serial, or not EMS at all)
// is not the incident's to release.
bool EmsUnitOwned(const BackupUnit* units, int32_t slot,
                  int32_t role, int32_t serial) {
    if (slot < 0 || slot >= kBkSlotCount) return false;
    const BackupUnit& u = units[slot];
    return u.used && u.ems && u.emsRole == role &&
           u.emsSerial == serial;
}
bool EmsUnitLive(int32_t slot, int32_t role) {
    return EmsUnitOwned(g_bk.units, slot, role, g_ems.serial);
}
bool EmsUnitDeployed(int32_t slot, int32_t role) {
    return EmsUnitLive(slot, role) &&
           g_bk.units[slot].state == kBkOnScene;
}
// BACKUP MECHANICS #11 — EMS queue-style parking (parity
// E-10). An EMS-scene unit no longer parks on the generic
// slot table (alternating sides of the anchor, wherever the
// node snap lands): it queues BEHIND its incident anchor on
// one line, in the stop queue's own arithmetic — a fixed
// 1.0 m left lateral for every unit, the first unit's centre
// its own half-length + 1.5 m behind the anchor point (the
// queue's 1.5 m bumper clearance, measured from the point),
// each further unit one full length + 1.5 m behind the
// previous — under the same occupancy step-back as the
// generic path (BackupParkOccupied; stepped candidates are
// re-tested, the last is accepted regardless). The position
// still node-resolves like the generic path (an incident
// anchor is a scene point, not a vehicle on the road — the
// stop queue can skip the snap only because its frame is
// the officer's car); the heading follows the snap, or the
// anchor heading on the raw fallback, as the generic path.
//
// Who queues: the incident machine's own units — the
// EMS-stamped ambulance and firetruck (u.ems, roles 1/2),
// and the incident coroner, which is deliberately NOT
// EMS-stamped (the stamp would switch off the generic
// service work cycle that clears it) and is identified by
// the live incident's coronerSlot instead; the g_ems.active
// term keeps the zero-initialised coronerSlot (0) from
// naming slot 0 before the first incident. Menu-requested
// services are unanchored player calls, not incident units,
// and keep the generic park (with #11's step-back). The
// coroner queues in its OWN anchor frame (the body point it
// was requested at, heading e.ah) — where the lines converge,
// the shared occupancy test keeps the vehicles apart.
// E-05's accepted single-body coroner sequencing is NOT
// touched: this is parking geometry only.
// Queue index: the same-incident units that already hold a
// park point (Enroute / OnScene) ahead of this one — the
// stopSlot rule. A unit dismissed mid-incident frees its
// place in the count, and the occupancy step-back separates
// any pair the count reissues.
int32_t BackupEmsQueueIndex(const BackupUnit& u, int32_t slot) {
    const int32_t serial = u.ems ? u.emsSerial : g_ems.serial;
    int32_t q = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (i == slot) continue;
        const BackupUnit& o = g_bk.units[i];
        if (!o.used) continue;
        if (o.state != kBkEnroute && o.state != kBkOnScene)
            continue;
        const bool family =
            (o.ems && o.emsSerial == serial) ||
            (g_ems.active && g_ems.coronerSlot == i &&
             g_ems.serial == serial);
        if (family) ++q;
    }
    return q;
}
bool BackupEmsParkPoint(const BackupUnit& u, int32_t slot,
                        Vector3& out, float& outH) {
    const bool coroner =
        !u.ems && g_ems.active && g_ems.coronerSlot == slot;
    if (!u.ems && !coroner) return false;
    const int32_t q = BackupEmsQueueIndex(u, slot);
    const float lenU = BackupModelLength(u.vehModel);
    const float rad = u.ah * 0.017453292f;
    const float s = DoorSin(rad), c = DoorCos(rad);
    const float ox = -1.0f; // the queue line: left, every unit
    float oy = -(lenU * 0.5f + 1.5f + float(q) * (lenU + 1.5f));
    ProbeBackupNatives();
    ProbeStopNatives();
    Vector3 pt = MakeVec(u.ax, u.ay, u.az);
    float ph = u.ah;
    for (int32_t step = 0; step < 4; ++step) {
        const float x = u.ax + s * oy + c * ox;
        const float y = u.ay + c * oy - s * ox;
        bool snapped = false;
        if (g_bkn.nodeHead) {
            Vector3 node;
            float h = 0;
            if (PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                    MakeVec(x, y, u.az), &node, &h, 1, 3.0f,
                    0.0f)) {
                pt = node;
                ph = h;
                snapped = true;
            }
        }
        if (!snapped) {
            float z = u.az;
            if (g_sn.groundZ) {
                float gz = 0;
                if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                        MakeVec(x, y, u.az + 40.0f), &gz, false,
                        false))
                    z = gz;
            }
            pt = MakeVec(x, y, z);
            ph = u.ah;
        }
        if (step == 3 || !BackupParkOccupied(slot, pt)) break;
        oy -= lenU + 1.5f; // one slot further back, same line
    }
    out = pt;
    outH = ph;
    return true;
}
// The body the coroner works: an EMS-registered deceased
// patient first (the hand-off), else the callout A3 body —
// the shipped behaviour everywhere else.
Ped EmsCoronerBodyPed() {
    if (g_ems.coronerBody &&
        ENTITY::DOES_ENTITY_EXIST(g_ems.coronerBody))
        return g_ems.coronerBody;
    return CalloutRolePed(kCoRoleBody);
}

// Batch 2 B-7: the coroner works the body. PC's Coroner.cs
// dealWithBody, ported onto the shipped 20 s work window:
// the two doctors walk to PC's offsets at the body, the
// driver photographs (camera prop + anim, three flashes at
// PC's 900/1500/1500 ms gaps, quantized to the 250 ms
// supervision beat), the second doctor tends the body, the
// report carries the real cause, and the body is bagged and
// deleted. The beats are opportunistic inside the window —
// the 20 s completion fires regardless, exactly as shipped.
// The shutter sound and the in-scene cause subtitle are NOT
// ported (no in-tree sound hook for a camera shutter; the
// report carries the cause). PC's walk speed is 8.0f; the
// doctors walk at the shipped 1.0f guard walk (the 20 s
// window accommodates it).
Ped EmsCoronerTendActor(BackupUnit& u) {
    Ped actor = BackupUnitOfficer(u, 1);
    if (!actor || !ENTITY::DOES_ENTITY_EXIST(actor) ||
        ENTITY::IS_ENTITY_DEAD(actor, false))
        actor = u.driver;
    if (!actor || !ENTITY::DOES_ENTITY_EXIST(actor) ||
        ENTITY::IS_ENTITY_DEAD(actor, false))
        return 0;
    return actor;
}
bool EmsCoronerTend(BackupUnit& u) {
    // The tend loop: the game's own time-of-death idle
    // (net_peds_juggalo_hideout.sch:2094-2098,
    // "amb@medic@standing@timeofdeath@idle_a" / "idle_a",
    // AF_LOOPING). PC plays tendtodead@enter/base — that
    // dict is not cited anywhere in build 2699's scripts,
    // so it stays out.
    Ped actor = EmsCoronerTendActor(u);
    if (!actor) return false;
    ProbeBackupNatives();
    if (!g_bkn.playAnim) return false;
    if (g_bkn.reqAnimDict)
        STREAMING::REQUEST_ANIM_DICT(
            "amb@medic@standing@timeofdeath@idle_a");
    if (!g_bkn.hasAnimDict ||
        !STREAMING::HAS_ANIM_DICT_LOADED(
            "amb@medic@standing@timeofdeath@idle_a"))
        return false;
    TASK::TASK_PLAY_ANIM(
        actor, "amb@medic@standing@timeofdeath@idle_a",
        "idle_a", 8.0f, -8.0f, -1, 1, 0.0f, false, 0, false);
    // The tend supersedes the guard task — claim the post
    // as held so the guard call does not reissue the walk
    // over the anim.
    if (actor == u.driver)
        u.guardA = true;
    else if (actor == BackupUnitOfficer(u, 1))
        u.guardB = true;
    return true;
}
void EmsCoronerBeat(BackupUnit& u, Ped playerPed, int32_t now) {
    Ped body = EmsCoronerBodyPed();
    if (!body || !ENTITY::DOES_ENTITY_EXIST(body)) return;
    ProbeEmsNatives();
    ProbeBackupNatives();
    Vector3 bp = ENTITY::GET_ENTITY_COORDS(body, true);
    if (u.corStage == 0) {
        // The photo starts when the driver is on his post.
        if (!u.guardA) return;
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(playerPed, true);
        const float dx = pp.x - bp.x, dy = pp.y - bp.y;
        if (dx * dx + dy * dy > 60.0f * 60.0f) {
            // Too far to photograph (PC's 60 m gate): tend
            // only. The bag model streams while the tend
            // runs (photo skipped: request it here instead).
            if (g_emsn.createObj)
                STREAMING::REQUEST_MODEL(0xC83B7CA7u);
            u.corStage = 2;
            return;
        }
        u.corStage = 1;
        u.corAt = now;
        u.corFlash = 0;
        // The photo anim: the game's own photography
        // interaction (net_interactions.sch:2352-2356,
        // "anim@mp_player_intupperphotography" / "idle_a",
        // looped). PC plays idle_a_fp; that clip is not
        // cited anywhere in build 2699's scripts, so it
        // stays out. The dict must already be loaded — a
        // not-yet-streamed dict means the photo runs
        // without the pose (flashes + prop still run).
        if (g_bkn.playAnim) {
            if (g_bkn.reqAnimDict)
                STREAMING::REQUEST_ANIM_DICT(
                    "anim@mp_player_intupperphotography");
            if (g_bkn.hasAnimDict &&
                STREAMING::HAS_ANIM_DICT_LOADED(
                    "anim@mp_player_intupperphotography"))
                TASK::TASK_PLAY_ANIM(
                    u.driver, "anim@mp_player_intupperphotography",
                    "idle_a", 8.0f, -8.0f, -1, 1, 0.0f, false, 0,
                    false);
        }
        // The models stream while the photo runs (the bag is
        // created at the 20 s completion, ~15 s from here).
        if (g_emsn.createObj) {
            STREAMING::REQUEST_MODEL(0xB34D3EADu); // prop_ing_camera_01
            STREAMING::REQUEST_MODEL(0xC83B7CA7u); // prop_ld_binbag_01
        }
        return;
    }
    if (u.corStage == 1) {
        // The camera prop, placed where PC puts it (chest
        // height, just in front of the driver, facing him).
        // Requested when the photo started; created on the
        // first beat the model is loaded.
        if (!u.corCam && g_emsn.createObj) {
            const uint32_t camModel = 0xB34D3EADu;
            if (STREAMING::HAS_MODEL_LOADED(camModel)) {
                Vector3 dp =
                    ENTITY::GET_ENTITY_COORDS(u.driver, true);
                const float dh =
                    ENTITY::GET_ENTITY_HEADING(u.driver);
                Vector3 cp = CalloutOffset(dp, dh, 0.33f, 0.0f);
                cp.z += 0.68f;
                Object cam = OBJECT::CREATE_OBJECT(camModel, cp,
                                                   false, false,
                                                   false);
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(camModel);
                if (cam) {
                    ENTITY::SET_ENTITY_HEADING(cam, dh - 180.0f);
                    if (g_p2n.freezePos)
                        ENTITY::FREEZE_ENTITY_POSITION(cam, true);
                    u.corCam = cam;
                }
            }
        }
        // PC's three flashes at 900/1500/1500 ms, quantized
        // to the 250 ms supervision beat (+1000/+2500/+4000).
        const int32_t flashAt[3] = {1000, 2500, 4000};
        if (u.corFlash < 3 &&
            now - u.corAt >= flashAt[u.corFlash]) {
            if (g_emsn.spotLight) {
                Vector3 dp =
                    ENTITY::GET_ENTITY_COORDS(u.driver, true);
                const float dh =
                    ENTITY::GET_ENTITY_HEADING(u.driver);
                Vector3 fp = CalloutOffset(dp, dh, 0.5f, 0.0f);
                Vector3 dir = MakeVec(bp.x - dp.x, bp.y - dp.y,
                                      bp.z - dp.z);
                const float dl = DoorSqrt(
                    dir.x * dir.x + dir.y * dir.y +
                    dir.z * dir.z);
                if (dl > 0.01f) {
                    dir.x /= dl;
                    dir.y /= dl;
                    dir.z /= dl;
                }
                GRAPHICS::DRAW_SPOT_LIGHT(fp, dir, 100, 100, 100,
                                          90.0f, 50.0f, 90.0f,
                                          80.0f, 90.0f);
            }
            ++u.corFlash;
        }
        if (now - u.corAt >= 5000) {
            // Photo done: prop away, driver's pose cleared,
            // the second doctor tends.
            if (u.corCam) {
                Object o = u.corCam;
                u.corCam = 0;
                if (g_emsn.deleteObj) ENTITY::DELETE_OBJECT(&o);
            }
            if (g_sn.clearTasks && u.driver &&
                ENTITY::DOES_ENTITY_EXIST(u.driver))
                TASK::CLEAR_PED_TASKS(u.driver);
            u.guardA = false; // re-guard next beat — unless
            // the tend takes the driver instead (EmsCoronerTend
            // claims his post then).
            u.corStage = 2;
        }
        return;
    }
    if (u.corStage == 2) {
        // The tend starts when its dict is loaded; the stage
        // holds at 2 until it plays (stage 3 = tending).
        if (EmsCoronerTend(u)) u.corStage = 3;
        return;
    }
    // corStage 3: tending — nothing to reissue.
}
// Batch 2 B-7: the completion — the real cause, the bag, the
// 15 m/s cruise away. The cause is read now (by the end of
// the 20 s examination the death data is settled); the bag
// goes on unless the body is in a vehicle (PC's condition);
// the body is deleted either way; the unit cruises off at
// PC's 15.0f. The model was requested when the beats
// started, so it is streamed by now; if it is not, the body
// is still deleted (a missing bag is a gap, not a stranded
// body).
void EmsCoronerFinish(BackupUnit& u, Ped body) {
    ProbeEmsNatives();
    // A camera prop still up at completion goes away with
    // the examination.
    if (u.corCam) {
        Object o = u.corCam;
        u.corCam = 0;
        if (g_emsn.deleteObj) ENTITY::DELETE_OBJECT(&o);
    }
    if (g_emsn.causeDeath) {
        const uint32_t cause =
            uint32_t(PED::GET_PED_CAUSE_OF_DEATH(body));
        const int32_t idx = EmsCoronerCauseIndex(cause);
        if (idx >= 0) g_bk.reportCause = idx;
    }
    if (!PED::IS_PED_IN_ANY_VEHICLE(body, false) &&
        g_emsn.createObj) {
        const uint32_t bagModel = 0xC83B7CA7u; // prop_ld_binbag_01
        if (STREAMING::HAS_MODEL_LOADED(bagModel)) {
            Vector3 bp = ENTITY::GET_ENTITY_COORDS(body, true);
            Object bag = OBJECT::CREATE_OBJECT(bagModel, bp, false,
                                               false, false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(bagModel);
            if (bag) {
                ENTITY::SET_ENTITY_HEADING(
                    bag, ENTITY::GET_ENTITY_HEADING(body));
                g_ems.coronerBag = bag;
            }
        } else {
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(bagModel);
        }
    }
    if (g_emsn.delPed) {
        Ped b = body;
        ENTITY::DELETE_PED(&b);
    }
    u.departMode = 2;
    u.depSpeed = 15.0f;
}
// Peds another subsystem owns at the scene: unit crews, the
// partner, custody prisoners. They are never EMS patients.
bool EmsIsCrewOrOwned(Ped p, Ped playerPed) {
    if (!p || p == playerPed) return true;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (!u.used) continue;
        for (int32_t ord = 0; ord < 4; ++ord)
            if (p == BackupUnitOfficer(u, ord)) return true;
        if (p == u.dog) return true;
    }
    if (g_bk.partnerPed && p == g_bk.partnerPed) return true;
    if (CustodyHasEntry(p)) return true;
    return false;
}
// Classify a candidate: -1 not a patient, kEmsClsTreat
// treatable, kEmsClsDead the dead-on-arrival class.
int32_t EmsClassifyPed(Ped p) {
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) return -1;
    if (ENTITY::IS_ENTITY_DEAD(p, false)) return kEmsClsDead;
    if (PED::IS_PED_IN_ANY_VEHICLE(p, false)) {
        // A casualty still seated counts only in a wreck (the
        // MVA case): the car stopped and badly damaged.
        Vehicle v = PED::GET_VEHICLE_PED_IS_IN(p, false);
        if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return -1;
        if (ENTITY::GET_ENTITY_SPEED(v) > 0.5f) return -1;
        if (!g_emsn.engHealth ||
            VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v) > 700.0f)
            return -1;
    }
    bool hurt = false;
    if (g_emsn.maxHealth) {
        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(p);
        if (mh > 0 && ENTITY::GET_ENTITY_HEALTH(p) < mh)
            hurt = true;
    }
    if (!hurt && g_emsn.injured && PED::IS_PED_INJURED(p))
        hurt = true;
    if (!hurt && g_emsn.ragdoll && PED::IS_PED_RAGDOLL(p))
        hurt = true;
    return hurt ? kEmsClsTreat : -1;
}
// Batch 2 B-6, heal-in-place (his decision): there is no
// clone native in the tree (PB4: zero CLONE_PED hits), so a
// revived patient is the SAME body getting up — RESURRECT_PED
// + health to the stabilize level (the same mh * 3 / 5
// EmsFinishTreatment writes), tasks cleared. The roll is
// 25% (build data: BetterEMS's API proves revival exists
// but states no rate). An unprobed die or a failed
// resurrect means no revive, never a guessed one; a failure
// registers dead exactly as shipped.
bool EmsTryRevive(Ped p) {
    ProbeEmsNatives();
    if (!g_emsn.resurrect || !g_emsn.setHealth ||
        !g_sn.randomInt)
        return false;
    if (MISC::GET_RANDOM_INT_IN_RANGE(0, 99) >= 25) return false;
    PED::RESURRECT_PED(p);
    if (g_emsn.maxHealth) {
        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(p);
        if (mh > 0)
            ENTITY::SET_ENTITY_HEALTH(p, mh * 3 / 5, 0);
    }
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(p);
    return !ENTITY::IS_ENTITY_DEAD(p, false);
}
// Candidate handles around a scene: the nearby enumeration
// (the port-proven plain-array form, anchored on a ped who
// is AT the scene) plus the live callout scene's peds — the
// primary casualty source — merged in.
int32_t EmsGatherCandidates(Ped anchor, Ped* out,
                            int32_t cap) {
    int32_t nc = 0;
    if (g_emsn.nearby && anchor &&
        ENTITY::DOES_ENTITY_EXIST(anchor)) {
        Ped found[16];
        int32_t n = PED::GET_PED_NEARBY_PEDS(anchor, found, -1);
        if (n < 0) n = 0;
        if (n > 16) n = 16;
        for (int32_t i = 0; i < n && nc < cap; ++i)
            out[nc++] = found[i];
    }
    if (g_co.scene.used)
        for (int32_t i = 0; i < 4 && nc < cap; ++i)
            if (g_co.scene.peds[i]) out[nc++] = g_co.scene.peds[i];
    return nc;
}
bool EmsCandidateAtScene(Ped p, Ped playerPed, float x,
                         float y) {
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
    // G-10 (2026-10-28 gameplay audit): the retained coroner
    // body is a prior incident's hand-off, never this one's
    // patient. This filter is the one both consumers share —
    // EmsScanPatients (registration + the deceased increment)
    // and EmsCountCasualties (fire composition) — so excluding
    // the handle here keeps the body out of both.
    if (g_ems.coronerBody && p == g_ems.coronerBody)
        return false;
    if (EmsIsCrewOrOwned(p, playerPed)) return false;
    if (g_emsn.pedType && PED::GET_PED_TYPE(p) == 28)
        return false; // animals are not patients
    Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
    const float dx = pp.x - x, dy = pp.y - y;
    return dx * dx + dy * dy <=
           kEmsPatientRadius * kEmsPatientRadius;
}
int32_t EmsCountCasualties(Ped anchor, Ped playerPed, float x,
                           float y) {
    Ped cand[24];
    const int32_t nc = EmsGatherCandidates(anchor, cand, 24);
    Ped seen[24];
    int32_t ns = 0, count = 0;
    for (int32_t i = 0; i < nc; ++i) {
        Ped p = cand[i];
        bool dup = false;
        for (int32_t j = 0; j < ns; ++j)
            if (seen[j] == p) dup = true;
        if (dup) continue;
        seen[ns++] = p;
        if (!EmsCandidateAtScene(p, playerPed, x, y)) continue;
        if (EmsClassifyPed(p) >= 0) ++count;
    }
    return count;
}
bool EmsFireNear(float x, float y, float z) {
    ProbeEmsNatives();
    if (g_emsn.firePos) {
        Vector3 fp;
        if (FIRE::GET_CLOSEST_FIRE_POS(&fp, MakeVec(x, y, z))) {
            const float dx = fp.x - x, dy = fp.y - y,
                        dz = fp.z - z;
            if (dx * dx + dy * dy < 50.0f * 50.0f &&
                dz < 30.0f && dz > -30.0f)
                return true;
        }
    }
    return false;
}
bool EmsMvaAt(float x, float y, float z) {
    ProbeEmsNatives();
    if (!g_emsn.engHealth || !g_sn.closestVeh) return false;
    Vehicle v = VEHICLE::GET_CLOSEST_VEHICLE(MakeVec(x, y, z),
                                             kEmsPatientRadius,
                                             0, 71);
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return false;
    return VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v) < 850.0f;
}

// --- Zone ------------------------------------------------------
void EmsZoneCreate() {
    EmsState& e = g_ems;
    if (e.zoneLive || !g_tmn.zoneAdd) return;
    const int32_t idx = VEHICLE::ADD_ROAD_NODE_SPEED_ZONE(
        MakeVec(e.ax, e.ay, e.az), kEmsZoneRadius, kEmsZoneSpeed,
        false);
    if (idx >= 0) {
        e.zone = idx;
        e.zoneLive = true;
    }
}
void EmsZoneRemove() {
    EmsState& e = g_ems;
    if (!e.zoneLive) return;
    e.zoneLive = false;
    if (g_tmn.zoneRemove)
        VEHICLE::REMOVE_ROAD_NODE_SPEED_ZONE(e.zone);
}

// Batch 2 B-17: clear a patient's medic anim (the kneel
// loop) when the treatment ends for any reason. The flag
// lives on the patient; the task is cleared on the medic.
void EmsClearMedicAnim(EmsPatient& pat) {
    if (!pat.treatAnim) return;
    pat.treatAnim = false;
    Ped m = pat.medic;
    if (m && ENTITY::DOES_ENTITY_EXIST(m) && g_sn.clearTasks)
        TASK::CLEAR_PED_TASKS(m);
}

// --- Registry hygiene -------------------------------------------
void EmsReleasePatient(EmsPatient& pat) {
    EmsClearMedicAnim(pat); // Batch 2 B-17: the medic stops
    // kneeling over a released patient.
    Ped p = pat.ped;
    pat.used = false;
    if (!p || pat.isPlayer) return;
    if (!ENTITY::DOES_ENTITY_EXIST(p)) return;
    // The coroner's body keeps its registration until the
    // coroner chain is done with it (EmsTick watches the slot).
    if (p == g_ems.coronerBody) return;
    if (g_sn.pedDone) ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
}
void EmsResetIncident() {
    EmsState& e = g_ems;
    EmsZoneRemove();
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        if (e.patients[i].used) EmsReleasePatient(e.patients[i]);
    e.active = false;
    e.phase = 0;
    e.ambSlot = -1;
    e.fireSlot = -1;
    e.fireWanted = e.fireSent = e.fireCleared = false;
    e.escalated = false;
    e.scanned = false;
    e.treated = e.transported = e.deceased = 0;
}
void EmsTeardown() {
    EmsResetIncident();
    g_ems.suggLive = false;
    if (g_ems.coronerBody &&
        ENTITY::DOES_ENTITY_EXIST(g_ems.coronerBody)) {
        Ped p = g_ems.coronerBody;
        if (g_sn.pedDone) ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
    }
    g_ems.coronerBody = 0;
    g_ems.coronerSlot = -1;
    // Batch 2 B-7: the body bag goes with the teardown.
    if (g_ems.coronerBag) {
        Object o = g_ems.coronerBag;
        g_ems.coronerBag = 0;
        ProbeEmsNatives();
        if (g_emsn.deleteObj) ENTITY::DELETE_OBJECT(&o);
    }
}

bool EmsStartAt(float x, float y, float z, float h, Ped playerPed);

// --- Dispatch suggestion ----------------------------------------
// A callout / pursuit ending with casualties reports in here
// (the hooks pass the scene point + the scene's peds; the
// player himself counts as a casualty below 90% health).
void EmsNoteCasualties(float x, float y, float z,
                       const Ped* peds, int32_t n) {
    if (g_ems.active || g_ems.suggLive) return;
    Ped playerPed = 0;
    if (!PlayerReady(playerPed)) return;
    ProbeEmsNatives();
    bool any = false;
    for (int32_t i = 0; i < n && !any; ++i) {
        Ped p = peds[i];
        if (!p || p == playerPed) continue;
        if (EmsClassifyPed(p) >= 0) any = true;
    }
    if (!any && g_emsn.maxHealth &&
        !ENTITY::IS_ENTITY_DEAD(playerPed, false)) {
        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(playerPed);
        if (mh > 0 &&
            ENTITY::GET_ENTITY_HEALTH(playerPed) * 10 < mh * 9)
            any = true;
    }
    if (!any) return;
    g_ems.suggLive = true;
    g_ems.suggAt = MISC::GET_GAME_TIMER() + 30000;
    g_ems.suggX = x;
    g_ems.suggY = y;
    g_ems.suggZ = z;
    BackupLog("emssuggest", 1, 0);
}
bool EmsSuggestionLive() {
    return g_ems.suggLive &&
           MISC::GET_GAME_TIMER() <= g_ems.suggAt;
}
void EmsSuggestionText(StrBuf& out) {
    out.Add("Ambulance - casualties on scene");
}
void EmsSuggestionAccept() {
    if (!EmsSuggestionLive()) return;
    Ped ped = 0;
    const float x = g_ems.suggX, y = g_ems.suggY, z = g_ems.suggZ;
    g_ems.suggLive = false;
    if (!PlayerReady(ped)) return;
    EmsStartAt(x, y, z, ENTITY::GET_ENTITY_HEADING(ped), ped);
}

// --- Response composition ---------------------------------------
bool EmsSendFire() {
    EmsState& e = g_ems;
    const int32_t slot = BackupRequestUnitAt(
        kBkFiretruck, 1, e.ax, e.ay, e.az, e.ah);
    if (slot < 0) return false;
    BackupUnit& u = g_bk.units[slot];
    u.ems = true;
    u.emsRole = 2;
    u.emsSerial = e.serial;
    u.releaseFar = 200.0f;
    e.fireSlot = slot;
    e.fireSent = true;
    return true;
}
// Start an incident at a scene point. Composition runs the
// INI rules over what is known AT the call: fire / MVA at the
// point, the patients visible from here, and each service's
// nearest station distance. Returns false when no ambulance
// unit is available.
bool EmsStartAt(float x, float y, float z, float h,
                Ped playerPed) {
    if (g_ems.active) return false;
    ProbeEmsNatives();
    EmsState& e = g_ems;
    e.ax = x;
    e.ay = y;
    e.az = z;
    e.ah = h;
    const int32_t slot = BackupRequestUnitAt(kBkAmbulance, 1, x,
                                             y, z, h);
    if (slot < 0) {
        Notify("EMS: no ambulance available");
        return false;
    }
    e.active = true;
    e.serial = ++g_emsSerial;
    e.phase = 0;
    e.phaseAt = MISC::GET_GAME_TIMER();
    e.ambSlot = slot;
    e.fireSlot = -1;
    e.fireWanted = e.fireSent = e.fireCleared = false;
    e.escalated = false;
    e.scanned = false;
    e.treated = e.transported = e.deceased = 0;
    e.zoneLive = false;
    e.tickAt = 0;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        e.patients[i].used = false;
    {
        BackupUnit& u = g_bk.units[slot];
        u.ems = true;
        u.emsRole = 1;
        u.emsSerial = e.serial;
        u.releaseFar = 200.0f;
    }
    e.hospital = EmsNearestHospital(x, y);
    const int32_t known = EmsCountCasualties(playerPed, playerPed,
                                             x, y);
    const float fireDist = EmsNearestOf(kEmsFireStations, 7, x, y);
    const float ambDist = EmsNearestOf(kEmsAmbStations, 6, x, y);
    e.fireWanted = EmsComposeFire(EmsFireNear(x, y, z),
                                  EmsMvaAt(x, y, z), known,
                                  fireDist, ambDist, false,
                                  false);
    bool fireOk = false;
    if (e.fireWanted) fireOk = EmsSendFire();
    BackupLog("ems", fireOk ? 1 : 0, known);
    return true;
}
// The Services EMS row. A second call while an incident runs
// near the player is the SecondCall: what the composition
// held back (the firetruck) rolls now.
void EmsManualCall() {
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    ProbeEmsNatives();
    if (g_ems.active) {
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
        const float d =
            EmsDist2D(pp.x, pp.y, g_ems.ax, g_ems.ay);
        if (d > 75.0f) {
            Notify("EMS is working another scene");
            return;
        }
        if (g_ems.fireSent) {
            Notify("EMS: full response already rolling");
            return;
        }
        if (EmsComposeFire(false, false, 0, 0.0f, 0.0f, true,
                            !g_ems.fireSent)) {
            if (EmsSendFire()) {
                g_ems.escalated = true;
                Notify("EMS: fire unit rolling as first "
                       "responder");
                return;
            }
        }
        Notify("EMS: ambulance is already responding");
        return;
    }
    Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
    EmsStartAt(pp.x, pp.y, pp.z, ENTITY::GET_ENTITY_HEADING(ped),
               ped);
}
// When the ambulance is on scene: find and register the
// patients (once per scan — EmsTick re-runs this every 5 s
// in phase 1, Batch 2 B-20). Anchored on the ambulance
// driver (a ped AT the scene); the callout peds merge in.
// The player joins the registry below his 90% threshold.
// Returns the number of patients newly registered (the
// re-scan's "more patients found" count).
int32_t EmsScanPatients(Ped playerPed) {
    EmsState& e = g_ems;
    e.scanned = true;
    int32_t added = 0;
    Ped anchor = 0;
    if (e.ambSlot >= 0 && e.ambSlot < kBkSlotCount)
        anchor = g_bk.units[e.ambSlot].driver;
    Ped cand[24];
    const int32_t nc = EmsGatherCandidates(anchor, cand, 24);
    Ped seen[24];
    int32_t ns = 0;
    // G-14 I-B1: the eligible player registers BEFORE the
    // NPC loop below. He used to register last of all, so a
    // registry filled by eight NPCs silently cost him the
    // advertised treatment slot — and he can never arrive
    // through the NPC loop instead (EmsCandidateAtScene
    // excludes the player via EmsIsCrewOrOwned), so this
    // block is his only door either way.
    // The player as a patient (INI [Player]:
    // TreatPlayerInjuries = true, threshold 0.9).
    if (!ENTITY::IS_ENTITY_DEAD(playerPed, false) &&
        g_emsn.maxHealth) {
        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(playerPed);
        if (mh > 0 &&
            ENTITY::GET_ENTITY_HEALTH(playerPed) * 10 < mh * 9) {
            const int32_t idx =
                EmsPatientRegister(e.patients, playerPed,
                                   kEmsClsTreat);
            if (idx >= 0) {
                e.patients[idx].isPlayer = true;
                ++added;
            }
        }
    }
    for (int32_t i = 0; i < nc; ++i) {
        Ped p = cand[i];
        bool dup = false;
        for (int32_t j = 0; j < ns; ++j)
            if (seen[j] == p) dup = true;
        if (dup) continue;
        seen[ns++] = p;
        if (!EmsCandidateAtScene(p, playerPed, e.ax, e.ay))
            continue;
        int32_t cls = EmsClassifyPed(p);
        if (cls < 0) continue;
        if (cls == kEmsClsDead && EmsTryRevive(p)) {
            // Batch 2 B-6: the same body gets up — he is a
            // treatable patient now, not a coroner case.
            cls = kEmsClsTreat;
            Notify("EMS: a patient was revived");
        }
        if (cls == kEmsClsTreat &&
            EmsTreatableCount(e.patients) >= kEmsLoadBunks)
            continue; // Batch 2 B-13: the bunks are full —
        // he is simply not registered (not deleted, not
        // treated, not a patient).
        const int32_t idx =
            EmsPatientRegister(e.patients, p, cls);
        if (idx < 0) continue;
        ++added;
        EmsPatient& pat = e.patients[idx];
        if (g_p2n.mission)
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, true, true);
        // Link the persona: the report resolves its seed
        // and touches the durable person record. The owner
        // is stamped with the slot: pat.ped is zeroed when
        // the patient is loaded for transport, so the report
        // cannot validate the slot against it (Gate C-EMS).
        pat.personaSlot = PersonaEnsureSlot(p);
        if (pat.personaSlot >= 0) pat.personaOwner = p;
        if (cls == kEmsClsDead) ++e.deceased;
    }
    return added;
}

// --- Treatment ---------------------------------------------------
int32_t EmsCollectMedics(Ped* out, int32_t cap) {
    int32_t n = 0;
    for (int32_t s = 0; s < kBkSlotCount && n < cap; ++s) {
        const BackupUnit& u = g_bk.units[s];
        if (!u.used || !u.ems || u.emsSerial != g_ems.serial)
            continue;
        if (u.state != kBkOnScene) continue;
        if (u.emsRole != 1) continue; // Batch 2 B-17: only
        // the ambulance crew treats; the firetruck crew
        // stands by.
        for (int32_t k = 0; k < 4 && n < cap; ++k) {
            Ped m = BackupUnitOfficer(u, k);
            if (!m || !ENTITY::DOES_ENTITY_EXIST(m)) continue;
            if (ENTITY::IS_ENTITY_DEAD(m, false)) continue;
            if (PED::IS_PED_IN_ANY_VEHICLE(m, false)) continue;
            out[n++] = m;
        }
    }
    return n;
}
bool EmsMedicBusy(Ped medic) {
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        const EmsPatient& p = g_ems.patients[i];
        if (p.used && p.medic == medic &&
            (p.state == kEmsPatTreat || p.state == kEmsPatLoad))
            return true;
    }
    return false;
}
void EmsLoadPatient(EmsPatient& pat) {
    EmsState& e = g_ems;
    pat.state = kEmsPatLoaded;
    ++e.transported;
    Ped p = pat.ped;
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) return;
    Vehicle amb = 0;
    if (e.ambSlot >= 0 && e.ambSlot < kBkSlotCount)
        amb = g_bk.units[e.ambSlot].veh;
    bool seated = false;
    if (amb && ENTITY::DOES_ENTITY_EXIST(amb)) {
        for (int32_t seat = 1; seat <= 2 && !seated; ++seat) {
            Ped occ = VEHICLE::GET_PED_IN_VEHICLE_SEAT(amb, seat,
                                                       false);
            if (!occ) {
                PED::SET_PED_INTO_VEHICLE(p, amb, seat);
                seated = true;
            }
        }
    }
    if (!seated) {
        // No free bunk (third patient on): the handoff is a
        // vanish, the same pattern as the tow / impound flow.
        if (g_emsn.delPed) ENTITY::DELETE_PED(&p);
    } else if (g_sn.pedDone) {
        ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
    }
    pat.ped = 0; // the unit's registry frees the ped now
}
void EmsFinishTreatment(EmsPatient& pat, Ped playerPed,
                        int32_t now) {
    EmsState& e = g_ems;
    EmsClearMedicAnim(pat); // Batch 2 B-17: the kneel loop
    // ends with the treatment.
    if (pat.isPlayer) {
        // INI [Player]: treated on scene, health and armour
        // restored to max (MaxArmorOnTreatPlayer = true).
        if (g_emsn.setHealth && g_emsn.maxHealth)
            ENTITY::SET_ENTITY_HEALTH(
                playerPed, ENTITY::GET_ENTITY_MAX_HEALTH(playerPed),
                0);
        if (g_emsn.setArmour) PED::SET_PED_ARMOUR(playerPed, 100);
        pat.state = kEmsPatDone;
        pat.medic = 0;
        ++e.treated;
        Notify("EMS: you're patched up - health and armour "
               "restored");
        return;
    }
    Ped p = pat.ped;
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) {
        pat.state = kEmsPatDone;
        pat.medic = 0;
        ++e.treated;
        return;
    }
    // Stabilized: health restored part-way (an on-scene
    // stabilize, the hospital does the rest), then loaded.
    if (g_emsn.setHealth && g_emsn.maxHealth) {
        const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(p);
        ENTITY::SET_ENTITY_HEALTH(p, mh * 3 / 5, 0);
    }
    if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(p);
    if (PED::IS_PED_IN_ANY_VEHICLE(p, false) && g_sn.leaveVeh)
        TASK::TASK_LEAVE_VEHICLE(
            p, PED::GET_VEHICLE_PED_IS_IN(p, false), 0);
    pat.state = kEmsPatLoad;
    pat.loadAt = now + 12000;
    ++e.treated;
}
// Batch 2 B-22: the fire unit can fight fire. STOP_FIRE_IN_RANGE
// is verified in dev_ng (commands_fire.sch:133, "Extinguishes
// fires within the specified radius"), the SDK and the host
// index (registered), and the game's own scripts use it to
// extinguish world fires at the player (FMMC_header.sch:
// 31675, 36495, 37987). The crew walks to the closest fire
// (the same 50 m rule the composition uses) and the range
// call fires once a crew member is within 20 m — the crew
// never has to reach the flames, and a beat after the fire
// dies the walk stops (no fire pos, no task).
void EmsFireBeat() {
    EmsState& e = g_ems;
    if (!EmsUnitDeployed(e.fireSlot, 2)) return;
    ProbeEmsNatives();
    if (!g_emsn.firePos) return;
    Vector3 fp;
    if (!FIRE::GET_CLOSEST_FIRE_POS(&fp,
                                    MakeVec(e.ax, e.ay, e.az)))
        return;
    const float dx = fp.x - e.ax, dy = fp.y - e.ay;
    if (dx * dx + dy * dy > 50.0f * 50.0f) return; // not our fire
    ProbeBackupNatives();
    const BackupUnit& u = g_bk.units[e.fireSlot];
    bool near = false;
    for (int32_t ord = 0; ord < 4; ++ord) {
        Ped o = BackupUnitOfficer(u, ord);
        if (!o || !ENTITY::DOES_ENTITY_EXIST(o) ||
            ENTITY::IS_ENTITY_DEAD(o, false))
            continue;
        if (PED::IS_PED_IN_ANY_VEHICLE(o, false)) continue;
        Vector3 op = ENTITY::GET_ENTITY_COORDS(o, true);
        const float ddx = fp.x - op.x, ddy = fp.y - op.y;
        if (ddx * ddx + ddy * ddy < 20.0f * 20.0f) near = true;
        if (g_bkn.goStraight)
            TASK::TASK_GO_STRAIGHT_TO_COORD(
                o, MakeVec(fp.x, fp.y, fp.z), 2.0f, -1, 0.0f,
                0.1f);
    }
    if (near && g_emsn.stopFire)
        FIRE::STOP_FIRE_IN_RANGE(fp, 10.0f);
}
void EmsWorkBeat(Ped playerPed, int32_t now) {
    EmsState& e = g_ems;
    Ped medics[4];
    const int32_t nm = EmsCollectMedics(medics, 4);
    // Housekeeping: walk-aways and losses.
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        EmsPatient& pat = e.patients[i];
        if (!pat.used) continue;
        if (pat.state == kEmsPatLoaded ||
            pat.state == kEmsPatDone || pat.state == kEmsPatLeft)
            continue;
        if (pat.isPlayer) {
            if (ENTITY::IS_ENTITY_DEAD(playerPed, false)) {
                EmsClearMedicAnim(pat); // Batch 2 B-17
                pat.state = kEmsPatDone;
                pat.medic = 0;
            }
            continue;
        }
        Ped p = pat.ped;
        if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) {
            EmsClearMedicAnim(pat); // Batch 2 B-17
            pat.state = kEmsPatDone;
            pat.medic = 0;
            continue;
        }
        if (ENTITY::IS_ENTITY_DEAD(p, false)) {
            // Slipped away under treatment: EMS counts them
            // and he becomes coroner-eligible (E-05): his
            // cls joins the scan's dead, so EmsBeginClearing's
            // body pick (cls == kEmsClsDead) finds him even
            // when he is the only death. deceased is counted
            // here exactly once (this state resolves Left and
            // the housekeeping skip above never revisits a
            // Left patient); cls has no other consumer on a
            // Left patient, so the report is unchanged.
            ++e.deceased;
            pat.cls = kEmsClsDead;
            Notify("EMS: a patient didn't make it");
            EmsClearMedicAnim(pat); // Batch 2 B-17: the medic
            // stops kneeling over the dead.
            pat.state = kEmsPatLeft;
            pat.medic = 0;
            continue;
        }
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
        const float dx = pp.x - e.ax, dy = pp.y - e.ay;
        const float d2 = dx * dx + dy * dy;
        if (pat.state == kEmsPatWait && d2 > 75.0f * 75.0f) {
            EmsReleasePatient(pat);
            continue;
        }
        if (pat.medic &&
            (!ENTITY::DOES_ENTITY_EXIST(pat.medic) ||
             ENTITY::IS_ENTITY_DEAD(pat.medic, false))) {
            EmsClearMedicAnim(pat); // Batch 2 B-17
            pat.state = kEmsPatWait;
            pat.medic = 0;
        }
    }
    // Assignments: free medic -> nearest waiting patient.
    for (int32_t m = 0; m < nm; ++m) {
        if (EmsMedicBusy(medics[m])) continue;
        int32_t best = -1;
        float bd = 1.0e18f;
        for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
            EmsPatient& pat = e.patients[i];
            if (!pat.used || pat.state != kEmsPatWait) continue;
            Ped p = pat.isPlayer ? playerPed : pat.ped;
            if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
            Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
            Vector3 mp = ENTITY::GET_ENTITY_COORDS(medics[m],
                                                   true);
            const float dx = pp.x - mp.x, dy = pp.y - mp.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 < bd) {
                bd = d2;
                best = i;
            }
        }
        if (best < 0) break;
        EmsPatient& pat = e.patients[best];
        Ped p = pat.isPlayer ? playerPed : pat.ped;
        int32_t treatMs = 5000;
        if (pat.isPlayer)
            treatMs = 8000;
        else if (g_emsn.maxHealth) {
            const int32_t mh = ENTITY::GET_ENTITY_MAX_HEALTH(p);
            if (mh > 0)
                treatMs =
                    5000 +
                    (mh - ENTITY::GET_ENTITY_HEALTH(p)) * 15000 /
                        mh;
        }
        pat.medic = medics[m];
        pat.treatAt = now + treatMs;
        pat.state = kEmsPatTreat;
        if (g_emsn.turnFace)
            TASK::TASK_TURN_PED_TO_FACE_ENTITY(medics[m], p, 2000);
    }
    // Tend the assigned patients.
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        EmsPatient& pat = e.patients[i];
        if (!pat.used) continue;
        if (pat.state == kEmsPatTreat) {
            Ped p = pat.isPlayer ? playerPed : pat.ped;
            Ped medic = pat.medic;
            if (!p || !ENTITY::DOES_ENTITY_EXIST(p) || !medic ||
                !ENTITY::DOES_ENTITY_EXIST(medic)) {
                EmsClearMedicAnim(pat); // Batch 2 B-17
                pat.state = kEmsPatWait;
                pat.medic = 0;
                continue;
            }
            Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
            Vector3 mp = ENTITY::GET_ENTITY_COORDS(medic, true);
            const float dx = pp.x - mp.x, dy = pp.y - mp.y;
            const float d = DoorSqrt(dx * dx + dy * dy);
            if (d > 1.8f) {
                pat.treatAnim = false; // the walk supersedes it
                if (g_bkn.goStraight)
                    TASK::TASK_GO_STRAIGHT_TO_COORD(
                        medic, MakeVec(pp.x, pp.y, pp.z), 2.0f, -1,
                        0.0f, 0.1f);
            } else if (!pat.treatAnim && g_bkn.playAnim) {
                // Batch 2 B-17: the medic kneels and works the
                // patient — the game's own medic kneel loop
                // (net_peds_juggalo_hideout.sch:1833,
                // "amb@medic@standing@kneel@idle_a" / "idle_a",
                // AF_LOOPING), issued once on entering the band
                // and cleared when the treatment ends. The dict
                // must be loaded first (the K9 sit pattern);
                // until it is, the shipped stand-still covers
                // the beat.
                ProbeBackupNatives();
                if (g_bkn.reqAnimDict)
                    STREAMING::REQUEST_ANIM_DICT(
                        "amb@medic@standing@kneel@idle_a");
                if (g_bkn.hasAnimDict && g_bkn.playAnim &&
                    STREAMING::HAS_ANIM_DICT_LOADED(
                        "amb@medic@standing@kneel@idle_a")) {
                    TASK::TASK_PLAY_ANIM(
                        medic, "amb@medic@standing@kneel@idle_a",
                        "idle_a", 8.0f, -8.0f, -1, 1, 0.0f, false,
                        0, false);
                    pat.treatAnim = true;
                } else if (g_sn.standStill) {
                    TASK::TASK_STAND_STILL(medic, 1000);
                }
            } else if (!pat.treatAnim && g_sn.standStill) {
                TASK::TASK_STAND_STILL(medic, 1000);
            }
            if (now >= pat.treatAt) {
                if (d > 4.0f)
                    pat.treatAt = now + 2000; // reach them first
                else
                    EmsFinishTreatment(pat, playerPed, now);
            }
            // The player walks away from his medic: treatment
            // is abandoned (not completed).
            if (pat.isPlayer && pat.state == kEmsPatTreat &&
                d > 60.0f) {
                EmsClearMedicAnim(pat); // Batch 2 B-17
                pat.state = kEmsPatDone;
                pat.medic = 0;
            }
        } else if (pat.state == kEmsPatLoad) {
            Ped p = pat.ped;
            if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) {
                pat.state = kEmsPatLoaded;
                ++e.transported;
                continue;
            }
            Vehicle amb = 0;
            if (e.ambSlot >= 0 && e.ambSlot < kBkSlotCount)
                amb = g_bk.units[e.ambSlot].veh;
            if (amb && ENTITY::DOES_ENTITY_EXIST(amb) &&
                g_bkn.goStraight) {
                Vector3 ap = ENTITY::GET_ENTITY_COORDS(amb, true);
                Vector3 pp = ENTITY::GET_ENTITY_COORDS(p, true);
                const float dx = pp.x - ap.x, dy = pp.y - ap.y;
                if (dx * dx + dy * dy < 2.6f * 2.6f) {
                    EmsLoadPatient(pat);
                    continue;
                }
                TASK::TASK_GO_STRAIGHT_TO_COORD(
                    p, MakeVec(ap.x, ap.y, ap.z), 1.0f, -1, 0.0f,
                    0.1f);
            }
            if (now >= pat.loadAt) EmsLoadPatient(pat);
        }
    }
    // Batch 2 B-22: the fire unit fights the fire on the
    // same 500 ms treatment beat.
    EmsFireBeat();
}

// --- Clearing, report, tick ---------------------------------------
void EmsUnloadAtHospital() {
    EmsState& e = g_ems;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        EmsPatient& pat = e.patients[i];
        if (!pat.used || pat.state != kEmsPatLoaded) continue;
        Ped p = pat.ped;
        pat.used = false;
        if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        if (PED::IS_PED_IN_ANY_VEHICLE(p, false) &&
            g_sn.leaveVeh)
            TASK::TASK_LEAVE_VEHICLE(
                p, PED::GET_VEHICLE_PED_IS_IN(p, false), 0);
        if (g_sn.pedDone) ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
    }
}
void EmsPostReport() {
    EmsState& e = g_ems;
    if (e.treated == 0 && e.transported == 0 && e.deceased == 0)
        Notify("EMS: no patients found at the scene");
    else {
        StrBuf msg;
        msg.Add("EMS incident report - treated ");
        msg.Num(e.treated);
        msg.Add(", transported ");
        msg.Num(e.transported);
        msg.Add(", deceased ");
        msg.Num(e.deceased);
        Notify(msg.buf);
    }
    if (e.transported > 0) {
        StrBuf msg;
        msg.Add("Transported to ");
        msg.Add(kEmsHospitals[e.hospital].name);
        Notify(msg.buf);
    }
    // The Records write: the journal event + each patient's
    // durable person record ensured and touched.
    PushEvent(LxApi::EV_EMS, e.treated,
              e.transported | (e.deceased << 8));
    bool any = false;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        EmsPatient& pat = e.patients[i];
        if (!pat.used || pat.personaSlot < 0) continue;
        const PersonaRec& pr = g_core.personas[pat.personaSlot];
        if (!pr.used || pr.ped != pat.personaOwner ||
            pr.seed == 0)
            continue;
        RecEnsure(pr.seed, pr.gender);
        any = true;
    }
    if (any) RecPersonsSave();
    BackupLog("emsreport", e.treated, e.transported);
}
void EmsBeginClearing(int32_t now) {
    EmsState& e = g_ems;
    e.phase = 3;
    e.phaseAt = now;
    EmsZoneRemove();
    // The dead go to the coroner chain (the shipped B7
    // service): one coroner unit, its body pick homed on the
    // first registered deceased patient. G-10 (2026-10-28
    // gameplay audit): strict serialization — while a prior
    // incident's hand-off is still retained (coronerBody != 0)
    // there is no new grant: this incident's deceased is
    // released at reset like any non-handed-off body, the
    // same silent no-grant outcome as a failed unit request
    // below. The guard opens again only when the body watch
    // clears coronerBody under its own rules.
    if (e.deceased > 0 && e.coronerBody == 0) {
        Ped body = 0;
        for (int32_t i = 0; i < kEmsMaxPatients && !body; ++i) {
            EmsPatient& pat = e.patients[i];
            if (pat.used && pat.cls == kEmsClsDead && pat.ped &&
                ENTITY::DOES_ENTITY_EXIST(pat.ped))
                body = pat.ped;
        }
        if (body) {
            Vector3 bp = ENTITY::GET_ENTITY_COORDS(body, true);
            const int32_t slot = BackupRequestUnitAt(
                kBkCoroner, 1, bp.x, bp.y, bp.z, e.ah);
            if (slot >= 0) {
                e.coronerBody = body;
                e.coronerSlot = slot;
                e.coronerBodyAt = now;
                Notify("EMS: deceased left for the coroner");
            }
        }
    }
    if (e.ambSlot >= 0 && e.ambSlot < kBkSlotCount &&
        g_bk.units[e.ambSlot].used) {
        BackupUnit& amb = g_bk.units[e.ambSlot];
        if (e.transported > 0) {
            // The hospital run (18) to the nearest hospital.
            amb.departMode = 1;
            amb.depX = kEmsHospitals[e.hospital].x;
            amb.depY = kEmsHospitals[e.hospital].y;
            amb.depZ = kEmsHospitals[e.hospital].z;
            amb.depSpeed = 18.0f; // INI DriveToHospitalSpeed
            amb.depArrived = false;
            amb.releaseFar = 200.0f;
        } else {
            // Nothing loaded: return pace (10).
            amb.departMode = 2;
            amb.depSpeed = 10.0f; // INI ReturnToStationSpeed
            amb.releaseFar = 200.0f;
        }
        BackupDismissUnit(e.ambSlot, false);
    }
    if (EmsUnitLive(e.fireSlot, 2)) {
        BackupUnit& fu = g_bk.units[e.fireSlot];
        fu.departMode = 2;
        fu.depSpeed = 10.0f;
        fu.releaseFar = 200.0f;
        BackupDismissUnit(e.fireSlot, false);
    }
}
// G-04 abort cleanup: the incident's own units, dismissed
// before an abort exit resets the incident. EmsResetIncident
// alone only forgets the slot numbers — the crews keep
// used && ems with no incident left to drive them (the
// supervisor's on-scene branch defers to the incident
// machine, and an EMS unit is never given the generic work
// timer), stranding them in their ground slots for the rest
// of the shift. The dismissal is EmsBeginClearing's own
// pattern, gated by EmsUnitLive — slot + ems flag + role +
// the incident serial stamped at dispatch — so only units
// this incident still owns are released: a unit freed and
// re-dispatched under another serial (or for another
// purpose) is never touched, and a unit already Leaving
// makes BackupDismissUnit a no-op. Idempotent: after the
// reset the slots read -1, so a second run selects nothing.
void EmsDismissIncidentUnits() {
    if (EmsUnitLive(g_ems.ambSlot, 1))
        BackupDismissUnit(g_ems.ambSlot, false);
    if (EmsUnitLive(g_ems.fireSlot, 2))
        BackupDismissUnit(g_ems.fireSlot, false);
}
void EmsTick(Ped playerPed, int32_t now) {
    ProbeEmsNatives();
    // Coroner body watch — runs with no incident too (the
    // hand-off outlives the incident): the body releases
    // when its coroner unit's registry entry is freed, or
    // after five minutes regardless.
    if (g_ems.coronerBody) {
        const bool slotGone =
            g_ems.coronerSlot < 0 ||
            g_ems.coronerSlot >= kBkSlotCount ||
            !g_bk.units[g_ems.coronerSlot].used;
        if (slotGone || now - g_ems.coronerBodyAt > 300000) {
            if (ENTITY::DOES_ENTITY_EXIST(g_ems.coronerBody)) {
                Ped p = g_ems.coronerBody;
                if (g_sn.pedDone)
                    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
            }
            // Batch 2 B-7: the bag goes with the hand-off.
            if (g_ems.coronerBag) {
                Object o = g_ems.coronerBag;
                g_ems.coronerBag = 0;
                ProbeEmsNatives();
                if (g_emsn.deleteObj) ENTITY::DELETE_OBJECT(&o);
            }
            g_ems.coronerBody = 0;
            g_ems.coronerSlot = -1;
        }
    }
    EmsState& e = g_ems;
    if (!e.active) return;
    if (now < e.tickAt) return;
    e.tickAt = now + kEmsTickMs;
    // The ambulance stood down mid-incident (dismissed /
    // freed / torn down): release the scene.
    if (e.phase <= 1 && !EmsUnitLive(e.ambSlot, 1)) {
        Notify("EMS: ambulance stood down - scene released");
        BackupLog("emsabort", e.phase, 0);
        // G-04: the ambulance is gone by construction, but a
        // live fire unit is this incident's to release —
        // dismiss it before the reset forgets its slot.
        EmsDismissIncidentUnits();
        EmsResetIncident();
        return;
    }
    if (e.phase == 0) {
        if (now - e.phaseAt > 180000) {
            // G-04: the abort exit dismisses the incident's
            // units and reports the failure first — the bare
            // reset stranded both crews, silently.
            Notify("EMS: response timed out - scene released");
            BackupLog("emsabort", e.phase, 1);
            EmsDismissIncidentUnits();
            EmsResetIncident();
            return;
        }
        if (EmsUnitDeployed(e.ambSlot, 1)) {
            EmsScanPatients(playerPed);
            EmsZoneCreate();
            // ClearFirstResponderIfAmbulanceOnScene: the
            // truck stands down en route when the ambulance
            // is working and every patient has a medic.
            if (e.fireSent &&
                !EmsUnitDeployed(e.fireSlot, 2)) {
                int32_t treatable = 0, medics = 0;
                for (int32_t i = 0; i < kEmsMaxPatients; ++i)
                    if (e.patients[i].used &&
                        e.patients[i].cls == kEmsClsTreat)
                        ++treatable;
                if (EmsUnitLive(e.ambSlot, 1)) medics += 2;
                if (medics > 0 && treatable <= medics) {
                    if (EmsUnitLive(e.fireSlot, 2))
                        BackupDismissUnit(e.fireSlot, false);
                    e.fireCleared = true;
                    e.fireSlot = -1;
                    if (e.escalated)
                        Notify("EMS: fire unit stood down - "
                               "ambulance on scene");
                }
            }
            e.phase = 1;
            e.phaseAt = now;
            e.rescanAt = now + kEmsRescanMs; // Batch 2 B-20
            int32_t total = 0;
            for (int32_t i = 0; i < kEmsMaxPatients; ++i)
                if (e.patients[i].used) ++total;
            if (total > 0) {
                StrBuf msg;
                msg.Add("EMS: on scene - ");
                msg.Num(total);
                msg.Add(" patient(s)");
                Notify(msg.buf);
            } else {
                Notify("EMS: on scene");
            }
        }
        return;
    }
    if (e.phase == 1) {
        // B-03 backstop: phase 1 gets phase 0's overall cap.
        // phaseAt was stamped on entry (the phase 0 -> 1
        // transition above is the only entry); without this,
        // a patient the medic can never get within 4 m of
        // pushes treatAt +2 s per beat forever and the
        // incident — and the EMS slot — never resolves.
        // Expiry exits through the abort cleanup (G-04):
        // the incident's units are dismissed and the failure
        // reported before the reset — the bare reset alone
        // stranded both crews in their ground slots.
        if (now - e.phaseAt > kEmsWorkTimeoutMs) {
            Notify("EMS: work timed out - scene released");
            BackupLog("emsabort", e.phase, 1);
            EmsDismissIncidentUnits();
            EmsResetIncident();
            return;
        }
        // Batch 2 B-20: the scan re-runs every 5 s (his
        // decision) — a casualty who arrives, or becomes a
        // casualty, after the ambulance is on scene registers
        // with the same classification, cap and exclusions.
        // EmsScanPatients refuses duplicates, so nobody is
        // counted twice and the deceased count never doubles.
        if (now >= e.rescanAt) {
            const int32_t found = EmsScanPatients(playerPed);
            e.rescanAt = now + kEmsRescanMs;
            if (found > 0) {
                StrBuf msg;
                msg.Add("EMS: ");
                msg.Num(found);
                msg.Add(" more patient(s) found on scene");
                Notify(msg.buf);
            }
        }
        EmsWorkBeat(playerPed, now);
        if (EmsPatientsResolved(e.patients))
            EmsBeginClearing(now);
        return;
    }
    if (e.phase == 3) {
        if (e.transported > 0) {
            bool arrived = false;
            if (e.ambSlot >= 0 && e.ambSlot < kBkSlotCount &&
                g_bk.units[e.ambSlot].used)
                arrived = g_bk.units[e.ambSlot].depArrived;
            if (arrived) {
                // Report BEFORE the unload: it reads the
                // patient registry the unload clears.
                EmsPostReport();
                EmsUnloadAtHospital();
                BackupFreeUnit(e.ambSlot);
                EmsResetIncident();
            } else if (now - e.phaseAt > 300000) {
                // Timed out en route: free what is left and
                // report anyway (registry hygiene).
                if (EmsUnitLive(e.ambSlot, 1))
                    BackupFreeUnit(e.ambSlot);
                EmsPostReport();
                EmsResetIncident();
            }
        } else {
            // Departures already issued; the units release
            // on their own Leaving rules at 200 m.
            EmsPostReport();
            EmsResetIncident();
        }
    }
}

// --- The tick --------------------------------------------------------------
// The car-fire observation watch (defined with the car-fire
// section below; hosted here on the 250 ms supervision beat).
void PursuitCarFireObserveTick();
// The bail exit supervisor (defined with the endings below;
// hosted here on the same beat — its state is file-scope
// precisely so this host keeps ticking it across pursuit
// teardown, which never gates this call).
void PursuitBailExitTick();

void BackupTick() {
    ProbeBackupNatives();
    // This section rides several custody-probed natives (enter /
    // go-to / fleeing / hands-up): probe them here too so Backup
    // never depends on Custody's tick having run first.
    ProbeCustodyNatives();
    if (g_backupStore && !g_bk.storeAdopted) {
        g_bk.storeAdopted = true;
        if (g_backupStore->hasLoaded)
            g_backupStore->data = g_backupStore->loaded;
    }
    bool anyActive = g_bk.partnerStage != 0 || g_bk.felonyActive ||
                     g_bk.suggLive || g_bk.reportPending;
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        if (g_bk.units[i].used) anyActive = true;
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (anyActive &&
        (!g_core.onDuty || (ready && ENTITY::IS_ENTITY_DEAD(ped, false)))) {
        // Off duty or down: the whole subsystem stands down and
        // hands its entities back (registry hygiene).
        BackupTeardownAll();
        g_bk.panicArmed = false;
        return;
    }
    if (!ready || !g_core.onDuty) {
        // Off duty: the auto-panic baselines go stale across the
        // snapshot restore — re-arm on the next shift.
        g_bk.panicArmed = false;
        return;
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    if (g_bk.suggLive && now > g_bk.suggAt) g_bk.suggLive = false;
    if (g_bk.reportPending && now >= g_bk.reportAt) {
        g_bk.reportPending = false;
        StrBuf name;
        if (g_bk.reportNamed)
            RecPersonName(g_bk.reportSeed, g_bk.reportGender, name);
        else
            name.Add("Unidentified person");
        static const char* const kCause[5] = {
            "blunt force trauma", "gunshot wounds",
            "sharp force injuries", "asphyxiation",
            "blunt force trauma (vehicular)"};
        StrBuf msg;
        msg.Add("Coroner's report: ");
        msg.Add(name.buf);
        msg.Add(" - cause of death: ");
        // Batch 2 B-7: the body's real cause when the
        // examination read one; the legacy canned text
        // otherwise (no cause data, or no body at all).
        if (g_bk.reportCause >= 0)
            msg.Add(kEmsCoronerCause[g_bk.reportCause]);
        else
            msg.Add(kCause[g_bk.reportSeed % 5]);
        Notify(msg.buf);
        BackupLog("autopsy", int32_t(g_bk.reportSeed & 0x7fffffff), 0);
    }
    BackupPursuitJoinTick(now);
    if (now < g_bk.superviseAt) return;
    g_bk.superviseAt = now + kBkSuperviseMs;
    // A fled stop's deferred dismissal: the pursuit never
    // claimed the units (flee on foot, or a busy pursuit
    // refused the latch) — they stand down now.
    if (g_bk.stopEndPendingAt &&
        now > g_bk.stopEndPendingAt + 2000) {
        const int32_t stamp = g_bk.stopEndStamp;
        g_bk.stopEndPendingAt = 0;
        BackupDismissStopUnits(stamp);
    }
    BackupAutoPanicTick(ped, now);
    PursuitCarFireObserveTick();
    PursuitBailExitTick();
    EmsTick(ped, now);
    // The pursuit tactic is evaluated once per beat, ahead
    // of the units that consume it (DECISION 5).
    BackupTacticTick(ped);
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        BackupSuperviseUnit(i, ped, now);
    for (int32_t i = 0; i < kBkGroundCap; ++i) {
        BackupUnit& u = g_bk.units[i];
        if (u.used && u.type == kBkK9 && u.state == kBkOnScene)
            BackupK9UnitBeat(u, ped, now);
    }
    BackupK9Tick(now);
    BackupPartnerTick(ped, now);
    BackupFelonyTick(ped, now);
}

// --- Menu (family 7, pages 17-21) -------------------------------------------
void BackupStatusCounts(int32_t& enroute, int32_t& onscene) {
    enroute = 0;
    onscene = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (!u.used) continue;
        if (u.state == kBkOnScene || u.state == kBkAirborne)
            ++onscene;
        else if (u.state == kBkLoading || u.state == kBkEnroute)
            ++enroute;
    }
}
void BackupStatusRow(const char*& label, StrBuf& value) {
    int32_t e = 0, s = 0;
    BackupStatusCounts(e, s);
    label = "Units";
    value.Num(s);
    value.Add(" on scene, ");
    value.Num(e);
    value.Add(" en route");
}
int32_t BackupUnitRowSlot(int32_t row) {
    int32_t n = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        if (!g_bk.units[i].used) continue;
        if (n == row) return i;
        ++n;
    }
    return -1;
}
int32_t BackupUnitRowCount() {
    int32_t n = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        if (g_bk.units[i].used) ++n;
    return n;
}
const char* BackupUnitStateText(const BackupUnit& u) {
    switch (u.state) {
        case kBkLoading: return "Responding";
        case kBkEnroute: return "En route";
        case kBkOnScene: return "On scene";
        case kBkLeaving: return "Leaving";
        case kBkAirborne: return "On station";
        default: return "-";
    }
}
int32_t BackupMenuRowCount() {
    switch (g_menu.page) {
        case 17: return 6;
        case 18: return 7;
        case 19: return 9;
        case 20: return 4;
        case 21: return BackupUnitRowCount() + 3;
        default: return 1;
    }
}
void BackupMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (g_menu.page) {
        case 17: // Assist — code is a row choice on this page only
            switch (row) {
                case 0: label = "Patrol unit"; value.Add("Code 2"); return;
                case 1: label = "Patrol unit"; value.Add("Code 3"); return;
                case 2: label = "State unit"; value.Add("Code 3"); return;
                case 3:
                    label = "K9 unit";
                    value.Add(BackupK9UnitOnScene() >= 0
                                  ? "Search"
                                  : "Code 3");
                    return;
                case 4:
                    label = "Partner";
                    value.Add(g_bk.partnerOn || g_bk.partnerStage != 0
                                  ? "On"
                                  : "Off");
                    return;
                default: BackupStatusRow(label, value); return;
            }
        case 18: // Pursuit — Code 3 by doctrine; rides the seam
            switch (row) {
                case 0:
                    label = "Pursuit unit";
                    value.Add(BackupPursuitActive() ? "Request"
                                                     : "No pursuit");
                    return;
                case 1:
                    label = "Spike strip ahead";
                    value.Add(PursuitSpikeText());
                    return;
                case 2:
                    label = "Roadblock ahead";
                    value.Add(PursuitRoadblockText());
                    return;
                case 3: {
                    label = "Air support";
                    const BackupUnit& air = g_bk.units[kBkAirSlot];
                    value.Add(air.used ? "On station - tap to dismiss"
                                       : "Request");
                    return;
                }
                case 4:
                    label = "PIT authorisation";
                    value.Add(PursuitPitText());
                    return;
                case 5:
                    label = "Hardcore joins";
                    value.Add(g_backupStore &&
                                      g_backupStore->data.hardcore
                                  ? "On (SWAT only)"
                                  : "Off");
                    return;
                default: BackupStatusRow(label, value); return;
            }
        case 19: // Tactical — Code 3 by doctrine
            switch (row) {
                case 0: label = "SWAT unit"; value.Add("Code 3"); return;
                case 1:
                    label = "Felony stop";
                    value.Add(g_bk.felonyActive
                                  ? "Running"
                                  : "Needs a stopped car");
                    return;
                case 2: label = "Panic button"; value.Add("3 + 2, Code 3"); return;
                case 3: label = "Group preset"; value.Add("EMS + Patrol"); return;
                case 4:
                    label = "Auto-panic";
                    value.Add(g_backupStore &&
                                      g_backupStore->data.autoPanic
                                  ? "On"
                                  : "Off");
                    return;
                case 5:
                    label = "Auto pkg: Patrol";
                    value.Add(g_backupStore &&
                                      g_backupStore->data.pkgPatrol
                                  ? "On (x2, Code 3)"
                                  : "Off");
                    return;
                case 6:
                    label = "Auto pkg: SWAT";
                    value.Add(g_backupStore &&
                                      g_backupStore->data.pkgSwat
                                  ? "On (Code 3)"
                                  : "Off");
                    return;
                case 7:
                    label = "Auto pkg: NOOSE";
                    value.Add(g_backupStore &&
                                      g_backupStore->data.pkgNoose
                                  ? "On (Code 3)"
                                  : "Off");
                    return;
                default: BackupStatusRow(label, value); return;
            }
        case 20: // Services — quiet arrivals (B8)
            switch (row) {
                case 0: // EMS — the Better EMS incident model
                    label = "EMS (ambulance)";
                    value.Add(g_ems.active ? "On scene" : "Request");
                    return;
                case 1: label = "Fire department"; value.Add("Request"); return;
                case 2: label = "Coroner"; value.Add("Request"); return;
                default: BackupStatusRow(label, value); return;
            }
        case 21: { // Units — the Unit Manager (B1)
            const int32_t n = BackupUnitRowCount();
            if (row < n) {
                const int32_t slot = BackupUnitRowSlot(row);
                const BackupUnit& u = g_bk.units[slot];
                label = "Unit";
                value.Add(kBackupTypeNames[u.type]);
                value.Add(" (");
                value.Add(kAgencyShort[u.agency]);
                value.Add(") - ");
                value.Add(BackupUnitStateText(u));
                return;
            }
            if (row == n) {
                label = "Dismiss all";
                value.Add(n > 0 ? "Send every unit home" : "-");
                return;
            }
            if (row == n + 1) {
                label = "Auto-dispatch";
                value.Add(g_backupStore &&
                                  g_backupStore->data.autoDispatch
                              ? "On"
                              : "Off (suggest only)");
                return;
            }
            BackupStatusRow(label, value);
            return;
        }
        default:
            label = "Backup";
            value.Add("-");
            return;
    }
}
void BackupToggleSetting(bool autoDispatch) {
    if (!g_backupStore) return;
    if (autoDispatch) {
        g_backupStore->data.autoDispatch =
            g_backupStore->data.autoDispatch ? 0 : 1;
        Notify(g_backupStore->data.autoDispatch
                   ? "Auto-dispatch: ON - mapped callouts roll "
                     "backup automatically"
                   : "Auto-dispatch: OFF - suggestions only");
    } else {
        g_backupStore->data.hardcore =
            g_backupStore->data.hardcore ? 0 : 1;
        Notify(g_backupStore->data.hardcore
                   ? "Hardcore joins: ON (SWAT only)"
                   : "Hardcore joins: OFF");
    }
    g_backupStore->Save();
}
// Auto-panic settings (Deadly Weapons section 1; Tactical page
// rows 4-7, beside the manual Panic row they automate).
// which: 0 = auto-panic master, 1/2/3 = the patrol/SWAT/NOOSE
// package toggles.
void BackupTogglePanicSetting(int32_t which) {
    if (!g_backupStore) return;
    BackupStoreData& d = g_backupStore->data;
    switch (which) {
        case 0:
            d.autoPanic = d.autoPanic ? 0 : 1;
            Notify(d.autoPanic
                       ? "Auto-panic: ON - gunfire at you calls backup"
                       : "Auto-panic: OFF");
            break;
        case 1:
            d.pkgPatrol = d.pkgPatrol ? 0 : 1;
            Notify(d.pkgPatrol ? "Auto-panic package: Patrol ON"
                               : "Auto-panic package: Patrol OFF");
            break;
        case 2:
            d.pkgSwat = d.pkgSwat ? 0 : 1;
            Notify(d.pkgSwat ? "Auto-panic package: SWAT ON"
                             : "Auto-panic package: SWAT OFF");
            break;
        default:
            d.pkgNoose = d.pkgNoose ? 0 : 1;
            Notify(d.pkgNoose ? "Auto-panic package: NOOSE ON"
                              : "Auto-panic package: NOOSE OFF");
            break;
    }
    g_backupStore->Save();
}
void BackupMenuActivateRow(int32_t row) {
    switch (g_menu.page) {
        case 17:
            switch (row) {
                case 0: BackupRequestUnit(kBkLocalPatrol, 2, false); return;
                case 1: BackupRequestUnit(kBkLocalPatrol, 3, false); return;
                case 2: BackupRequestUnit(kBkStatePatrol, 3, false); return;
                case 3:
                    if (BackupK9UnitOnScene() >= 0)
                        BackupK9SearchStart();
                    else
                        BackupRequestUnit(kBkK9, 3, false);
                    return;
                case 4: BackupPartnerToggle(); return;
                default: return;
            }
        case 18:
            switch (row) {
                case 0:
                    if (!BackupPursuitActive()) {
                        Notify("No active pursuit");
                        return;
                    }
                    BackupRequestUnit(
                        g_backupStore && g_backupStore->data.hardcore
                            ? kBkLocalSWAT
                            : kBkLocalPatrol,
                        3, true);
                    return;
                case 1:
                    if (!BackupPursuitActive()) {
                        Notify("No active pursuit");
                        return;
                    }
                    PursuitRequestSpike();
                    return;
                case 2:
                    if (!BackupPursuitActive()) {
                        Notify("No active pursuit");
                        return;
                    }
                    PursuitRequestRoadblock();
                    return;
                case 3:
                    if (g_bk.units[kBkAirSlot].used)
                        BackupDismissUnit(kBkAirSlot, true);
                    else
                        BackupRequestUnit(kBkLocalAir, 3, false);
                    return;
                case 5: BackupToggleSetting(false); return;
                default: return;
            }
        case 19:
            switch (row) {
                case 0: BackupRequestUnit(kBkLocalSWAT, 3, false); return;
                case 1:
                    if (g_bk.felonyActive) {
                        BackupFelonyEnd(false);
                        Notify("Felony stop stood down");
                    } else if (!BackupFelonyStart()) {
                        Notify("Felony stop: needs a stopped traffic "
                               "stop with the driver seated");
                    }
                    return;
                case 2: BackupRequestPackage(true); return;
                case 3: BackupRequestPackage(false); return;
                case 4: BackupTogglePanicSetting(0); return;
                case 5: BackupTogglePanicSetting(1); return;
                case 6: BackupTogglePanicSetting(2); return;
                case 7: BackupTogglePanicSetting(3); return;
                default: return;
            }
        case 20:
            switch (row) {
                case 0: EmsManualCall(); return;
                case 1: BackupRequestUnit(kBkFiretruck, 1, false); return;
                case 2: {
                    for (int32_t i = 0; i < kBkSlotCount; ++i)
                        if (g_bk.units[i].used &&
                            g_bk.units[i].type == kBkCoroner) {
                            Notify("Coroner: already dispatched");
                            return;
                        }
                    BackupRequestUnit(kBkCoroner, 1, false);
                    return;
                }
                default: return;
            }
        case 21: {
            const int32_t n = BackupUnitRowCount();
            if (row < n) {
                const int32_t slot = BackupUnitRowSlot(row);
                if (slot >= 0) BackupDismissUnit(slot, true);
                return;
            }
            if (row == n) {
                // Dismiss all sweeps THIS registry only — the
                // section 20 tow and the Custody transport are
                // other subsystems' machines and are never in
                // this list, so they survive it by construction.
                for (int32_t i = 0; i < kBkSlotCount; ++i)
                    if (g_bk.units[i].used)
                        BackupDismissUnit(i, false);
                Notify("Backup: all units dismissed");
                return;
            }
            if (row == n + 1) BackupToggleSetting(true);
            return;
        }
        default:
            return;
    }
}
void BackupMenuAdjustRow(int32_t row, int32_t dir) {
    (void)dir;
    if (g_menu.page == 17 && row == 4) BackupPartnerToggle();
    else if (g_menu.page == 18 && row == 5) BackupToggleSetting(false);
    else if (g_menu.page == 19 && row >= 4 && row <= 7)
        BackupTogglePanicSetting(row - 4);
    else if (g_menu.page == 21 &&
             row == BackupUnitRowCount() + 1)
        BackupToggleSetting(true);
}
bool BackupRowIsToggle(int32_t page, int32_t row) {
    if (page == 17) return row == 4;
    if (page == 18) return row == 5;
    if (page == 19) return row >= 4 && row <= 7;
    if (page == 21) return row == BackupUnitRowCount() + 1;
    return false;
}
void BackupMenuFooter(StrBuf& out) {
    switch (g_menu.page) {
        case 17: out.Add("The page sets the urgency - code is a choice here only"); return;
        case 18: out.Add("Pursuit tools arm with a live pursuit (LB+Right menu)"); return;
        case 19: out.Add("Tactical rolls Code 3 - auto-panic answers gunfire at you"); return;
        case 20: out.Add("Services arrive quiet - Code 1 doctrine"); return;
        case 21: out.Add("Dismiss all never touches tow or transport units"); return;
        default: out.Add("Backup"); return;
    }
}

// --- Self-tests (PHASE10; native-free) ---------------------------------------
bool BackupMatrixSelfTest() {
    bool ok = true;
    // Tier 3 packages (pure table): every Tier 3 descriptor
    // maps to a real package of 1-2 units with valid types and
    // response codes, and non-Tier-3 indices map to nothing.
    {
        BkT3Unit pkg[2];
        if (BackupTier3Package(82, pkg, 2) != 0) ok = false;
        if (BackupTier3Package(92, pkg, 2) != 0) ok = false;
        const int32_t wantN[9] = {1, 1, 2, 2, 1, 1, 1, 2, 2};
        for (int32_t k = 0; k < 9; ++k) {
            const int32_t n = BackupTier3Package(83 + k, pkg, 2);
            if (n != wantN[k]) ok = false;
            for (int32_t i = 0; i < n; ++i) {
                if (pkg[i].type < 0 || pkg[i].type >= kBkTypeCount)
                    ok = false;
                if (pkg[i].code < 2 || pkg[i].code > 3) ok = false;
            }
        }
        if (BackupTier3Package(87, pkg, 2) != 1 ||
            pkg[0].type != kBkK9)
            ok = false; // the K9 call fields a K9 unit
        if (BackupTier3Package(91, pkg, 2) != 2 ||
            pkg[0].type != kBkLocalSWAT)
            ok = false; // the shootout leads with SWAT
    }
    for (int32_t t = 0; t < kBkTypeCount; ++t) {
        bool anyVeh = false, anyPed = false;
        for (int32_t r = 0; r < kBkRegionCount; ++r) {
            const int32_t ag = kBackupMatrix[t][r];
            if (ag < 0 || ag >= 16) ok = false;
            const BackupDivDef& d = kBackupDivs[t][r];
            if (d.spawnDist != 150 && d.spawnDist != 200 &&
                d.spawnDist != 250)
                ok = false;
            for (int32_t v = 0; v < 4; ++v)
                if (d.vehModel[v]) anyVeh = true;
            for (int32_t p = 0; p < 3; ++p)
                if (d.pedModel[p]) anyPed = true;
        }
        if (!anyVeh || !anyPed) ok = false;
    }
    // Capability doctrine (B3): services never pursue; SWAT is
    // felony-capable; the bike carries all three flags (PR's
    // explicit SpecialUnits entry).
    if (BackupTypeFlag(kBkAmbulance, 1)) ok = false;
    if (BackupTypeFlag(kBkFiretruck, 1)) ok = false;
    if (BackupTypeFlag(kBkCoroner, 1)) ok = false;
    if (!BackupTypeFlag(kBkLocalSWAT, 2)) ok = false;
    if (!BackupTypeFlag(kBkBike, 1) || !BackupTypeFlag(kBkBike, 2) ||
        !BackupTypeFlag(kBkBike, 4))
        ok = false;
    if (kBackupZoneCount != 96) ok = false;
    return ok;
}
bool BackupRegistrySelfTest() {
    BackupUnit units[kBkSlotCount] = {};
    bool ok = true;
    // Fill the ground cap; the fifth ground request must refuse.
    for (int32_t i = 0; i < kBkGroundCap; ++i) {
        const int32_t s = BackupFindSlot(units, kBkLocalPatrol);
        if (s < 0 || s >= kBkGroundCap) ok = false;
        else units[s].used = true;
    }
    if (BackupFindSlot(units, kBkLocalPatrol) != -1) ok = false;
    // The air slot is separate: still free at a full ground cap.
    const int32_t air = BackupFindSlot(units, kBkLocalAir);
    if (air != kBkAirSlot) ok = false;
    else units[air].used = true;
    if (BackupFindSlot(units, kBkLocalAir) != -1) ok = false;
    // Counts: mark two on scene (one ground, the air unit).
    units[0].state = kBkOnScene;
    units[kBkAirSlot].state = kBkAirborne;
    if (BackupCountState(units, true) != 2) ok = false;
    if (BackupCountState(units, false) != 3) ok = false;
    // Dismiss-all dry run: the registry empties completely.
    for (int32_t i = 0; i < kBkSlotCount; ++i) units[i].used = false;
    if (BackupCountState(units, true) != 0 ||
        BackupCountState(units, false) != 0)
        ok = false;
    if (BackupFindSlot(units, kBkLocalPatrol) != 0) ok = false;
    // The pursuit seam: state flips through the named setter
    // and reads back through the predicate (the Pursuit build
    // drives exactly this pair; handles stay null here).
    BackupSetPursuit(true, 0, 0, false);
    if (!BackupPursuitActive()) ok = false;
    BackupSetPursuit(false, 0, 0, false);
    if (BackupPursuitActive()) ok = false;
    // The settings store roundtrips.
    BackupStoreData d;
    d.autoDispatch = 1;
    d.hardcore = 1;
    uint32_t w[4];
    int32_t n = 0;
    BackupPack(d, w, n);
    BackupStoreData back;
    if (!BackupUnpack(w, 4, back) || back.autoDispatch != 1 ||
        back.hardcore != 1)
        ok = false;
    // Batch 2 (BF5, B-10): the guard-post fallback order —
    // a live suspect wins at any officer-anchor distance;
    // without one the officer anchor only takes over once
    // the scene has moved on (> 25 m); at or under it the
    // shipped midpoint stands.
    if (BackupGuardFallbackLevel(true, 0.0f) != 0) ok = false;
    if (BackupGuardFallbackLevel(true, 100.0f) != 0) ok = false;
    if (BackupGuardFallbackLevel(false, 0.0f) != 2) ok = false;
    if (BackupGuardFallbackLevel(false, 25.0f) != 2) ok = false;
    if (BackupGuardFallbackLevel(false, 25.5f) != 1) ok = false;
    // The 10 m watch position: toward the vehicle when
    // there is one; the officer's facing when there is not
    // (heading 0 faces world +X here). Tolerance, not
    // equality: DoorCos/DoorSin/DoorSqrt are Taylor/Newton
    // approximations (~1e-5), so the pins allow 0.01.
    {
        float wx = 0.0f, wy = 0.0f;
        BackupGuardWatchPoint(0.0f, 0.0f, 0.0f, 10.0f, 0.0f, true,
                              wx, wy);
        if (wx < 9.99f || wx > 10.01f || wy < -0.01f || wy > 0.01f)
            ok = false;
        BackupGuardWatchPoint(0.0f, 0.0f, 0.0f, 0.0f, 10.0f, true,
                              wx, wy);
        if (wx < -0.01f || wx > 0.01f || wy < 9.99f || wy > 10.01f)
            ok = false;
        BackupGuardWatchPoint(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false,
                              wx, wy);
        if (wx < 9.99f || wx > 10.01f || wy < -0.01f || wy > 0.01f)
            ok = false;
    }
    // The nearest-candidate pick: nearest live wins; the
    // earliest wins an exact tie; exactly at range is out
    // (strict <, the partner's rule); nothing live is none.
    {
        BackupGuardCand c[3] = {{100, 5.0f, 0.0f, 0.0f, true},
                                {101, 3.0f, 0.0f, 0.0f, true},
                                {102, 1.0f, 0.0f, 0.0f, false}};
        if (BackupGuardNearestIdx(c, 3, 0.0f, 0.0f, 20.0f) != 1)
            ok = false;
        BackupGuardCand t[2] = {{100, 3.0f, 0.0f, 0.0f, true},
                                {101, -3.0f, 0.0f, 0.0f, true}};
        if (BackupGuardNearestIdx(t, 2, 0.0f, 0.0f, 20.0f) != 0)
            ok = false;
        BackupGuardCand e[1] = {{100, 20.0f, 0.0f, 0.0f, true}};
        if (BackupGuardNearestIdx(e, 1, 0.0f, 0.0f, 20.0f) != -1)
            ok = false;
        if (BackupGuardNearestIdx(c, 0, 0.0f, 0.0f, 20.0f) != -1)
            ok = false;
    }
    return ok;
}
bool BackupPickSelfTest() {
    bool ok = true;
    // Region resolution against regions.xml's own membership.
    if (BackupRegionForZone("DOWNT") != kBkRegCity) ok = false;
    if (BackupRegionForZone("DAVIS") != kBkRegCounty) ok = false;
    if (BackupRegionForZone("SANDY") != kBkRegBlaine) ok = false;
    if (BackupRegionForZone("PROL") != kBkRegNY) ok = false;
    if (BackupRegionForZone("CMSW") != kBkRegChiliad) ok = false;
    // The Chiliad case-variant rows (audit F-D01): regions.xml
    // also lists both ids under Blaine with all-caps spellings;
    // the Chiliad rows must win the case-insensitive lookup.
    if (BackupRegionForZone("MTChil") != kBkRegChiliad) ok = false;
    if (BackupRegionForZone("PalFor") != kBkRegChiliad) ok = false;
    if (BackupRegionForZone("downt") != kBkRegCity) ok = false;
    if (BackupRegionForZone("NOPE") != kBkRegCity) ok = false;
    if (BackupRegionForZone(nullptr) != kBkRegCity) ok = false;
    // Weighted pick edges.
    const int32_t w1[3] = {0, 5, 0};
    for (int32_t r = 0; r < 5; ++r)
        if (BackupWeightedPick(w1, 3, r) != 1) ok = false;
    const int32_t w0[2] = {0, 0};
    if (BackupWeightedPick(w0, 2, 0) != -1) ok = false;
    // Vehicle picks for a city patrol unit always land inside
    // the LSPD fleet (the loadout intersection), for any roll.
    for (int32_t roll = 0; roll < 5; ++roll) {
        uint32_t model = 0;
        int32_t pax = 0;
        if (!BackupPickVehicle(kBkLocalPatrol, kBkRegCity, 0,
                                roll * 7919, model, pax))
            ok = false;
        else if (!BackupModelInAgencyFleet(0, model))
            ok = false;
    }
    // The coroner always gets the PR division's van.
    {
        uint32_t model = 0;
        int32_t pax = 0;
        if (!BackupPickVehicle(kBkCoroner, kBkRegCity, 0, 0, model,
                               pax) ||
            model != 0xCFB3870Cu)
            ok = false;
    }
    // Ped picks resolve for a county patrol unit.
    {
        uint32_t model = 0;
        if (!BackupPickPed(kBkLocalPatrol, kBkRegCounty, 1, 12345,
                           model) ||
            model == 0)
            ok = false;
    }
    // Ped picks resolve for a CITY patrol unit and a city K9
    // unit (agency 0) — the 2026-11-14 downtown denial. LSPD's
    // loadouts are freemode-only (they dress the player), so
    // the loadout intersection used to empty the division pool
    // and the all-freemode fallback could not rescue it; the
    // pool's vanilla cops must survive the pick. The city
    // patrol pool's only candidacy is s_m_y_cop_01; the K9
    // pool adds s_f_y_cop_01.
    {
        uint32_t model = 0;
        if (!BackupPickPed(kBkLocalPatrol, kBkRegCity, 0, 12345,
                           model) ||
            model != 0x5E3DA4A4u)
            ok = false;
        model = 0;
        if (!BackupPickPed(kBkK9, kBkRegCity, 0, 12345, model) ||
            (model != 0x5E3DA4A4u && model != 0x15F8700Du))
            ok = false;
        // NOOSE (agency 6) carries the same freemode-only
        // loadout shape; its SWAT pool ped must survive too.
        model = 0;
        if (!BackupPickPed(kBkNooseSWAT, kBkRegCity, 6, 12345,
                           model) ||
            model != 0x8D8F1B10u)
            ok = false;
    }
    // The whole staffing grid resolves: every (type, region)
    // cell the matrix can produce staffs a vehicle AND an
    // officer for any roll — denials belong to the capacity
    // gate, never to an emptied pool.
    for (int32_t t = 0; t < kBkTypeCount; ++t)
        for (int32_t r = 0; r < kBkRegionCount; ++r) {
            const int32_t agency = BackupAgencyFor(t, r);
            for (int32_t roll = 0; roll < 3; ++roll) {
                uint32_t model = 0;
                int32_t pax = 0;
                if (!BackupPickVehicle(t, r, agency, roll * 7919,
                                       model, pax) ||
                    model == 0)
                    ok = false;
                model = 0;
                if (!BackupPickPed(t, r, agency, roll * 7919,
                                   model) ||
                    model == 0)
                    ok = false;
            }
        }
    // B5 pins (EXTENDED-SCAN X-12).
    {
        // B-3: the vehicle selects the loadout, shipped order —
        // a vehicle held only by LSSD's second loadout picks
        // loadout 1; a first-loadout vehicle picks 0; no
        // vehicle (the partner's case) picks 0.
        const AgencyLoadoutsDef& lssd = kAgencyLoadouts[1];
        uint32_t onlySecond = 0;
        for (int32_t v = 0; v < lssd.items[1].vehicleCount; ++v) {
            const uint32_t cand = lssd.items[1].vehicles[v];
            bool inFirst = false;
            for (int32_t w = 0; w < lssd.items[0].vehicleCount; ++w)
                if (lssd.items[0].vehicles[w] == cand) inFirst = true;
            if (!inFirst) { onlySecond = cand; break; }
        }
        if (!onlySecond || BackupPickLoadout(1, onlySecond) != 1)
            ok = false;
        if (BackupPickLoadout(1, lssd.items[0].vehicles[0]) != 0)
            ok = false;
        if (BackupPickLoadout(0, 0) != 0) ok = false;
        if (BackupPickLoadout(-1, 0) != -1) ok = false;
        // B-2: crew sizes follow the loadout's NumPeds — NOOSE
        // SWAT fields 4, LSPD Patrol 2, SAHP Motor 1, and the
        // LSSD Patrol 1..2 range produces both ends.
        for (int32_t roll = 0; roll < 10; ++roll) {
            if (BackupCrewSizeRoll(6, 0, roll * 131) != 4) ok = false;
            if (BackupCrewSizeRoll(0, 0, roll * 131) != 2) ok = false;
            if (BackupCrewSizeRoll(2, 0, roll * 131) != 1) ok = false;
        }
        bool saw1 = false, saw2 = false;
        for (int32_t roll = 0; roll < 40; ++roll) {
            const int32_t n = BackupCrewSizeRoll(1, 0, roll * 37);
            if (n == 1) saw1 = true;
            else if (n == 2) saw2 = true;
            else ok = false;
        }
        if (!saw1 || !saw2) ok = false;
        // B-1/B-3: county patrol seats pick as individuals —
        // across rolls the LSSD Patrol entries produce both
        // sheriff models AND both inventories (the patrol /
        // patrol_stun split on one model proves the entry,
        // not the model, carries the armament).
        bool sawM = false, sawF = false, sawInv0 = false,
             sawInv1 = false;
        for (int32_t roll = 0; roll < 60; ++roll) {
            uint32_t model = 0;
            int32_t inv = -1;
            if (!BackupPickCrewSeat(kBkLocalPatrol, kBkRegCounty,
                                    1, 0, roll * 7919, model, inv)) {
                ok = false;
                break;
            }
            if (model == 0xB144F9B9u) sawM = true;
            else if (model == 0x4161D042u) sawF = true;
            else ok = false;
            if (inv == 0) sawInv0 = true;
            else if (inv == 1) sawInv1 = true;
            else ok = false;
        }
        if (!sawM || !sawF || !sawInv0 || !sawInv1) ok = false;
        // The freemode-waiver agency still staffs its seat and
        // binds the agency-default inventory.
        {
            uint32_t model = 0;
            int32_t inv = -1;
            if (!BackupPickCrewSeat(kBkLocalPatrol, kBkRegCity, 0,
                                    0, 12345, model, inv) ||
                model != 0x5E3DA4A4u || inv != ResolveInventory(0, 0))
                ok = false;
        }
        // B-7: the highway override forces SAHP for StatePatrol
        // only, and only on a highway.
        if (BackupAgencyHighway(kBkStatePatrol, 1, true) != 2)
            ok = false;
        if (BackupAgencyHighway(kBkStatePatrol, 1, false) != 1)
            ok = false;
        if (BackupAgencyHighway(kBkLocalPatrol, 0, true) != 0)
            ok = false;
        if (BackupResolveAgency(kBkStatePatrol, kBkRegCounty,
                                true) != 2)
            ok = false;
        if (BackupResolveAgency(kBkStatePatrol, kBkRegCounty,
                                false) !=
            BackupAgencyFor(kBkStatePatrol, kBkRegCounty))
            ok = false;
        // B-9: the K9 divisions' own dogs ride the table.
        if (kBackupDivs[kBkK9][kBkRegCity].dogModel != 0x431FC24Cu)
            ok = false; // city: SHEPHERD
        if (kBackupDivs[kBkK9][kBkRegCounty].dogModel != 0x9563221Du)
            ok = false; // county: ROTTWEILER
        if (kBackupDivs[kBkK9][kBkRegBlaine].dogModel != 0x9563221Du)
            ok = false; // Blaine: ROTTWEILER
        if (kBackupDivs[kBkLocalPatrol][kBkRegCity].dogModel != 0)
            ok = false; // non-K9 rows carry no dog
    }
    return ok;
}

bool BackupPanicSelfTest() {
    bool ok = true;
    // The ported weapons table (Deadly Weapons section 1):
    // Weapons.yml holds 40 entries — the prep's "201" was the
    // file's line count. Rows are data-exact: hashes nonzero,
    // exactly 3 PanicIgnore rows, exactly one duplicate hash
    // (DW's own flare pair).
    if (kDwWeaponCount != 40) ok = false;
    int32_t ignored = 0, dups = 0;
    for (int32_t i = 0; i < kDwWeaponCount; ++i) {
        if (kDwWeapons[i].hash == 0) ok = false;
        if (kDwWeapons[i].panicIgnore) ++ignored;
        for (int32_t j = i + 1; j < kDwWeaponCount; ++j)
            if (kDwWeapons[j].hash == kDwWeapons[i].hash) ++dups;
    }
    if (ignored != 3 || dups != 1) ok = false;
    g_testReport.bkPanicWeapons = kDwWeaponCount;
    g_testReport.bkPanicIgnored = ignored;
    // Spot rows by hash (decimal in the YAML): the ignored
    // causes resolve ignored — including the flare conflict —
    // and live guns / unlisted guns do not.
    if (!PanicHashIgnored(0x3656C8C1u)) ok = false; // Stun_gun
    if (!PanicHashIgnored(0xB3944533u)) ok = false; // FireExtinguisher
    if (!PanicHashIgnored(0x47757124u)) ok = false; // Flare_Gun / Flare
    if (PanicHashIgnored(0x22D8FE39u)) ok = false;  // APPistol
    if (PanicHashIgnored(0x1B06D571u)) ok = false;  // Pistol
    if (PanicHashIgnored(0x83BF0278u)) ok = false;  // carbine (unlisted)
    return ok;
}
bool BackupAutoPanicSelfTest() {
    bool ok = true;
    // Tier math.
    if (PanicTierOfUnit(kBkLocalPatrol) != 0) ok = false;
    if (PanicTierOfUnit(kBkStatePatrol) != 0) ok = false;
    if (PanicTierOfUnit(kBkLocalSWAT) != 1) ok = false;
    if (PanicTierOfUnit(kBkNooseSWAT) != 2) ok = false;
    if (PanicTierOfUnit(kBkAmbulance) != -1) ok = false;
    if (PanicTierOfUnit(kBkCoroner) != -1) ok = false;
    if (PanicUnitForTier(0) != kBkLocalPatrol) ok = false;
    if (PanicUnitForTier(1) != kBkLocalSWAT) ok = false;
    if (PanicUnitForTier(2) != kBkNooseSWAT) ok = false;
    if (PanicEscalationTier(1, 0) != 0) ok = false;  // reinforce
    if (PanicEscalationTier(3, 0) != 1) ok = false;  // patrol+SWAT
    if (PanicEscalationTier(5, 1) != 2) ok = false;  // patrol+NOOSE
    if (PanicEscalationTier(7, 2) != 2) ok = false;  // top reinforce
    if (PanicEscalationTier(0, 0) != -1) ok = false; // nothing on
    // The decision machine, driven dry (no natives). Hashes:
    // Pistol 0x1B06D571 (live), Stun_gun 0x3656C8C1 (ignored).
    const uint32_t kPistolH = 0x1B06D571u;
    const uint32_t kStunH = 0x3656C8C1u;
    int32_t esc = -2;
    if (PanicDecide(false, false, kPistolH, false, 1, false, -1,
                    esc) != kPanicNone)
        ok = false;
    if (PanicDecide(true, false, kStunH, false, 1, false, -1,
                    esc) != kPanicIgnored)
        ok = false;
    // Ignored outranks the cooldown (a stun hit never calls).
    if (PanicDecide(true, true, kStunH, false, 1, false, -1,
                    esc) != kPanicIgnored)
        ok = false;
    if (PanicDecide(true, true, kPistolH, false, 1, false, -1,
                    esc) != kPanicCooldown)
        ok = false;
    if (PanicDecide(true, false, kPistolH, false, 1, false, -1,
                    esc) != kPanicBase)
        ok = false;
    // Not weapon damage at all: no table weapon, no fallback.
    if (PanicDecide(true, false, 0, false, 1, false, -1, esc) !=
        kPanicNone)
        ok = false;
    // An unlisted weapon still counts (the fallback's answer).
    if (PanicDecide(true, false, 0, true, 1, false, -1, esc) !=
        kPanicBase)
        ok = false;
    // No packages enabled: a live hit has nothing to send.
    if (PanicDecide(true, false, kPistolH, false, 0, false, -1,
                    esc) != kPanicNone)
        ok = false;
    // Escalation: patrol on scene + SWAT enabled -> SWAT.
    esc = -2;
    if (PanicDecide(true, false, kPistolH, false, 3, true, 0,
                    esc) != kPanicEscalate ||
        esc != 1)
        ok = false;
    // Patrol on scene, patrol only -> a reinforcing patrol.
    esc = -2;
    if (PanicDecide(true, false, kPistolH, false, 1, true, 0,
                    esc) != kPanicEscalate ||
        esc != 0)
        ok = false;
    // SWAT on scene, NOOSE enabled -> NOOSE.
    esc = -2;
    if (PanicDecide(true, false, kPistolH, false, 5, true, 1,
                    esc) != kPanicEscalate ||
        esc != 2)
        ok = false;
    // The settings roundtrip carries the panic fields, and a
    // legacy record (w[2]/w[3] zero) unpacks to the INI
    // defaults (auto-panic + patrol package on).
    BackupStoreData d;
    d.autoPanic = 0;
    d.pkgPatrol = 0;
    d.pkgSwat = 1;
    d.pkgNoose = 1;
    uint32_t w[4];
    int32_t n = 0;
    BackupPack(d, w, n);
    BackupStoreData back;
    if (!BackupUnpack(w, 4, back) || back.autoPanic != 0 ||
        back.pkgPatrol != 0 || back.pkgSwat != 1 ||
        back.pkgNoose != 1)
        ok = false;
    const uint32_t lw[4] = {1, 1, 0, 0};
    BackupStoreData leg;
    if (!BackupUnpack(lw, 4, leg) || leg.autoDispatch != 1 ||
        leg.hardcore != 1 || leg.autoPanic != 1 ||
        leg.pkgPatrol != 1 || leg.pkgSwat != 0 ||
        leg.pkgNoose != 0)
        ok = false;
    return ok;
}

// Better EMS dry runs (pure — no natives): the hospital
// table's shape + nearest-pick anchors, the patient registry
// ops, and the first-responder composition rules.
bool EmsTablesSelfTest() {
    bool ok = true;
    g_testReport.bkEmsHospitals = 4;
    for (int32_t i = 0; i < 4; ++i) {
        if (!kEmsHospitals[i].name || !kEmsHospitals[i].name[0])
            ok = false;
        if (kEmsHospitals[i].x == 0.0f &&
            kEmsHospitals[i].y == 0.0f)
            ok = false;
        for (int32_t j = i + 1; j < 4; ++j)
            if (kEmsHospitals[i].x == kEmsHospitals[j].x &&
                kEmsHospitals[i].y == kEmsHospitals[j].y)
                ok = false;
    }
    // Nearest-pick anchors: MRPD -> Pillbox, the Sandy
    // callout field -> Sandy, the Paleto field -> Paleto.
    if (EmsNearestHospital(452.0f, -980.0f) != 1) ok = false;
    if (EmsNearestHospital(1853.0f, 3688.0f) != 2) ok = false;
    if (EmsNearestHospital(-447.0f, 6013.0f) != 3) ok = false;
    if (EmsNearestHospital(-492.0f, -340.0f) != 0) ok = false;
    // Batch 2 B-7: the coroner cause map — PC's
    // determineCauseOfDeath verbatim (0 = no data; the blunt
    // five share one index; anything else is a firearm).
    if (EmsCoronerCauseIndex(0) != -1) ok = false;
    if (EmsCoronerCauseIndex(0x07FC7D7Au) != 0) ok = false;
    if (EmsCoronerCauseIndex(0xA36D413Eu) != 0) ok = false;
    if (EmsCoronerCauseIndex(0xA2719263u) != 1) ok = false;
    if (EmsCoronerCauseIndex(0xF9FBAEBEu) != 2) ok = false;
    if (EmsCoronerCauseIndex(0x99B507EAu) != 3) ok = false;
    if (EmsCoronerCauseIndex(0xCDC174B0u) != 4) ok = false;
    if (EmsCoronerCauseIndex(0xDF8E89EBu) != 5) ok = false;
    if (EmsCoronerCauseIndex(0x2024F4E8u) != 6) ok = false;
    if (EmsCoronerCauseIndex(0x8B7333FBu) != 7) ok = false;
    if (EmsCoronerCauseIndex(0x958A4A8Fu) != 8) ok = false;
    if (EmsCoronerCauseIndex(0x4E875F73u) != 8) ok = false;
    if (EmsCoronerCauseIndex(0x440E4788u) != 8) ok = false;
    if (EmsCoronerCauseIndex(0x84BD7BFDu) != 8) ok = false;
    if (EmsCoronerCauseIndex(0x678B81B1u) != 8) ok = false;
    if (EmsCoronerCauseIndex(0x12345678u) != 9) ok = false;
    if (!kEmsCoronerCause[0] || !kEmsCoronerCause[0][0] ||
        !kEmsCoronerCause[9] || !kEmsCoronerCause[9][0])
        ok = false;
    // Batch 2 B-20: the re-scan beat is exactly 10 ticks.
    if (kEmsRescanMs != 5000 || kEmsRescanMs % kEmsTickMs != 0)
        ok = false;
    return ok;
}
bool EmsPatientsSelfTest() {
    bool ok = true;
    EmsPatient arr[kEmsMaxPatients];
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        arr[i] = EmsPatient{};
    if (!EmsPatientsResolved(arr)) ok = false; // empty = resolved
    if (EmsPatientRegister(arr, 101, kEmsClsTreat) != 0)
        ok = false;
    if (arr[0].treatAnim) ok = false; // Batch 2 B-17: no
    // anim until a medic reaches the band
    if (EmsPatientRegister(arr, 101, kEmsClsTreat) != -1)
        ok = false; // duplicate refused
    const int32_t dead = EmsPatientRegister(arr, 102, kEmsClsDead);
    if (dead < 0) ok = false;
    // A dead-class patient registers already resolved (left).
    if (dead >= 0 && arr[dead].state != kEmsPatLeft) ok = false;
    if (EmsPatientsResolved(arr)) ok = false; // a Wait remains
    if (EmsPatientsInState(arr, kEmsPatWait) != 1) ok = false;
    if (EmsPatientRegister(arr, 103, kEmsClsTreat) < 0)
        ok = false;
    for (int32_t i = 0; i < kEmsMaxPatients; ++i) {
        Ped p = Ped(200 + i);
        EmsPatientRegister(arr, p, kEmsClsTreat);
    }
    if (EmsPatientRegister(arr, 999, kEmsClsTreat) != -1)
        ok = false; // full: overflow refused
    // Resolve everything and the predicate agrees.
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        if (arr[i].used) arr[i].state = kEmsPatDone;
    if (!EmsPatientsResolved(arr)) ok = false;
    // Batch 2 B-13: the bunk cap counts treatable non-player
    // patients only — the player never consumes a bunk, the
    // dead never load.
    EmsPatient cap[kEmsMaxPatients];
    for (int32_t i = 0; i < kEmsMaxPatients; ++i)
        cap[i] = EmsPatient{};
    if (EmsTreatableCount(cap) != 0) ok = false;
    EmsPatientRegister(cap, 301, kEmsClsTreat);
    EmsPatientRegister(cap, 302, kEmsClsTreat);
    if (EmsTreatableCount(cap) != 2) ok = false;
    EmsPatientRegister(cap, 303, kEmsClsDead);
    if (EmsTreatableCount(cap) != 2) ok = false; // dead: not counted
    EmsPatientRegister(cap, 304, kEmsClsTreat);
    if (EmsTreatableCount(cap) != 3) ok = false; // the counter
    // counts; the scan's >= 2 gate is what refuses the third
    cap[1].isPlayer = true;
    if (EmsTreatableCount(cap) != 2) ok = false; // player: not counted
    return ok;
}
bool EmsComposeSelfTest() {
    bool ok = true;
    // (fire, mva, patients, fireDist, ambDist, second, held)
    if (!EmsComposeFire(true, false, 0, 500.0f, 100.0f, false,
                        false))
        ok = false; // fire at the scene
    if (!EmsComposeFire(false, true, 0, 500.0f, 100.0f, false,
                        false))
        ok = false; // an MVA
    if (!EmsComposeFire(false, false, 3, 500.0f, 100.0f, false,
                        false))
        ok = false; // more than 2 patients
    if (EmsComposeFire(false, false, 2, 500.0f, 100.0f, false,
                       false))
        ok = false; // 2 patients, fire not closer enough
    if (EmsComposeFire(false, false, 1, 100.0f, 499.0f, false,
                       false))
        ok = false; // closer by 399 only
    if (!EmsComposeFire(false, false, 1, 100.0f, 500.0f, false,
                        false))
        ok = false; // closer by exactly 400
    if (!EmsComposeFire(false, false, 0, 0.0f, 0.0f, true, true))
        ok = false; // second call sends what was held back
    if (EmsComposeFire(false, false, 0, 0.0f, 0.0f, true, false))
        ok = false; // second call, nothing held back
    return ok;
}
// G-04 dry run (pure — no natives): the abort cleanup's
// ownership gate over a local registry. The dismissal itself
// tasks live crews and cannot run dry; what CAN be proven
// here is the selection the cleanup is allowed to make —
// exactly this incident's two units, and nothing else.
bool EmsAbortSelfTest() {
    bool ok = true;
    BackupUnit units[kBkSlotCount] = {};
    // Incident serial 7: its ambulance in slot 1, its fire
    // unit in slot 3.
    units[1].used = true;
    units[1].ems = true;
    units[1].emsRole = 1;
    units[1].emsSerial = 7;
    units[3].used = true;
    units[3].ems = true;
    units[3].emsRole = 2;
    units[3].emsSerial = 7;
    if (!EmsUnitOwned(units, 1, 1, 7)) ok = false;
    if (!EmsUnitOwned(units, 3, 2, 7)) ok = false;
    // Role confusion selects nothing: the ambulance is not
    // the incident's fire unit, nor the reverse.
    if (EmsUnitOwned(units, 1, 2, 7)) ok = false;
    if (EmsUnitOwned(units, 3, 1, 7)) ok = false;
    // The serial is the ownership token: a newer incident
    // (serial 8) does not own serial 7's units — and once
    // the slot's unit has been freed and re-dispatched
    // under serial 8, the serial-7 abort must not claim it.
    if (EmsUnitOwned(units, 1, 1, 8)) ok = false;
    units[1].emsSerial = 8;
    if (EmsUnitOwned(units, 1, 1, 7)) ok = false;
    if (!EmsUnitOwned(units, 1, 1, 8)) ok = false;
    units[1].emsSerial = 7;
    // A non-EMS unit (a patrol unit) is never the
    // incident's, whatever its stale role/serial fields say.
    units[0].used = true;
    units[0].ems = false;
    units[0].emsRole = 1;
    units[0].emsSerial = 7;
    if (EmsUnitOwned(units, 0, 1, 7)) ok = false;
    // A freed slot is nobody's.
    units[3].used = false;
    if (EmsUnitOwned(units, 3, 2, 7)) ok = false;
    // Out-of-range slots are refused.
    if (EmsUnitOwned(units, -1, 1, 7)) ok = false;
    if (EmsUnitOwned(units, kBkSlotCount, 1, 7)) ok = false;
    return ok;
}

// ===========================================================================
// Pursuit (PURSUIT.md) — the chase the Phase 3 flee outcomes and
// the Tier 2 callouts begin. Built per docs/PURSUIT-PREP.md as
// amended by docs/PR-OVERHAUL-PATCH.md P1-P2, and its section
// 2b (automatic roadblocks: levels 1-5 + the deployment engine).
//
// LATCH POINTS (the only two; no ambient pursuits, ever):
//   1. The traffic stop's flee-car outcome (the section 15
//      scenario roll's 7%): StopScenarioRoll tasks the wander and
//      ends the stop, then PursuitStartFromStop adopts the pair.
//      The roll, the stop and the flee task are untouched — the
//      pursuit takes the chase over from the flee, it does not
//      change how the flee happens.
//   2. Callout-born chases: the Tier 2 skins (stolen family,
//      HitAndRun, AggressiveDriver, Tractor, Manhunt, High Speed
//      Pursuit) hand their driver + vehicle over at the flee /
//      intercept (CalloutChaseFlee / the stage 21 latch). Live
//      T1 A2/A7 flees are ON FOOT by the Callouts design and
//      stay Custody work — there is no vehicle latch in them to
//      adopt (documented in PURSUIT.md).
//
// ONE pursuit, ONE struct, 500 ms supervision (prep section 7):
// the only per-frame work is the panel draw. The Backup seam
// (BackupSetPursuit) is driven from here — Backup owns pursuit-
// unit driving and the join machinery; this section supplies
// the state and the escalation signal and consumes the seam
// exactly as Backup built it.
//
// OWNERSHIP: the pursuit ADOPTS handles. Its cleanup is release
// + deregister, never deletion of origin-owned entities — the
// stop ended before the latch (its entities are ambient by
// then), and a callout-born pair stays in the scene registry,
// whose walk disposes of it under Callouts doctrine. What the
// pursuit itself creates, it cleans up itself: the suspect
// blip, the manual spike strip, and — since section 2b — the
// roadblock deployment (Backup-registry units by slot + TM
// placed props by handle; PursuitDeployCleanup walks both).
// ===========================================================================

// --- Lifetime stats (prep section 6; store LXP12) ----------------
// pursuits / won (arrested) / lost (escaped; a termination
// counts neither since PF-1) / PITs
// (clean judgements). Per-persona pursuit counters would need a
// PersonaRec layout change; the per-person record of a pursuit
// is the evading charge filed on the arrested ending (below).
void PursuitStatsPack(const PursuitStatsData& d, uint32_t* w,
                      int32_t& n) {
    n = 4;
    w[0] = uint32_t(d.pursuits);
    w[1] = uint32_t(d.won);
    w[2] = uint32_t(d.lost);
    w[3] = uint32_t(d.pits);
}
bool PursuitStatsUnpack(const uint32_t* w, int32_t n,
                        PursuitStatsData& d) {
    if (n < 4) return false;
    d.pursuits = int32_t(w[0]);
    d.won = int32_t(w[1]);
    d.lost = int32_t(w[2]);
    d.pits = int32_t(w[3]);
    return d.pursuits >= 0 && d.won >= 0 && d.lost >= 0 &&
           d.pits >= 0;
}
PursuitStore* g_pursuitStore = nullptr;
bool g_puStoreAdopted = false;
void PursuitStatsAdopt() {
    if (!g_pursuitStore || g_puStoreAdopted) return;
    if (g_pursuitStore->hasLoaded)
        g_pursuitStore->data = g_pursuitStore->loaded;
    g_puStoreAdopted = true;
}
void PursuitStatsSave() {
    if (g_pursuitStore) g_pursuitStore->Save();
}

// --- Natives (probed once) ---------------------------------------
// IS_VEHICLE_DRIVEABLE (commands_vehicle.sch:3194)
//   0x55a0c756c4a8220c — the wrecked/bail test.
// GET_VEHICLE_ENGINE_HEALTH (commands_vehicle.sch:3202)
//   0x20e1198e4672f72d — the engine-dead test (the SET side is
//   the Callouts-probed g_con.engineHealth).
// Everything else rides probed handles from the sections that
// own them: g_sn (drive wander / smart flee / leave vehicle /
// forward speed / blips), g_cun (hands up / handcuffs),
// g_tmn (tyre burst / place on ground), g_bkn (vehicle node),
// g_con (engine health set / model-loaded gate).
struct PursuitNatives {
    bool probed = false;
    bool driveable = false;
    bool engineHealthGet = false;
    bool shooting = false;    // IS_PED_SHOOTING (section 2b:
                              // shots fired raise the level)
    bool collided = false;    // HAS_ENTITY_COLLIDED_WITH_ANYTHING
                              // (the roadblock hit test)
    bool recordsColl = false; // SET_ENTITY_RECORDS_COLLISIONS
                              // (its required enabler)
    bool clockHours = false;  // GET_CLOCK_HOURS (night blocks
                              // get light props)
    // Car fire (section 15's shoot outcome, 2026-10-30): the
    // drive-by pair + its underneath query.
    bool driveBy = false;      // TASK_DRIVE_BY
    bool driveByUnder = false; // IS_DRIVEBY_TASK_UNDERNEATH_...
    bool driveByClear = false; // CLEAR_DRIVEBY_TASK_UNDERNEATH_...
    bool tyreCheck = false;    // IS_VEHICLE_TYRE_BURST (the
                               // spike hit's confirmation read,
                               // 2026-11-14)
};
PursuitNatives g_pun;
void ProbePursuitNatives() {
    if (g_pun.probed) return;
    g_pun.probed = true;
    g_pun.driveable = nativeIsAvailable(0x55a0c756c4a8220cULL);
    g_pun.engineHealthGet =
        nativeIsAvailable(0x20e1198e4672f72dULL);
    // Section 2b additions — every hash verified in dev_ng AND
    // registered in the host's native index before use:
    //   IS_PED_SHOOTING 0xe323e6755636a70e (commands_ped.sch:3799)
    //   HAS_ENTITY_COLLIDED_WITH_ANYTHING 0x5c5b446ad691dea2
    //     (commands_entity.sch:139)
    //   SET_ENTITY_RECORDS_COLLISIONS 0x3aa7fa9ba4f7a9e7
    //     (commands_entity.sch:972 — "must be called with TRUE
    //     before you can use HAS_ENTITY_COLLIDED_WITH_ANYTHING")
    //   GET_CLOCK_HOURS 0x09fc827691dace59 (Backup's probe).
    g_pun.shooting = nativeIsAvailable(0xe323e6755636a70eULL);
    g_pun.collided = nativeIsAvailable(0x5c5b446ad691dea2ULL);
    g_pun.recordsColl = nativeIsAvailable(0x3aa7fa9ba4f7a9e7ULL);
    g_pun.clockHours = nativeIsAvailable(0x09fc827691dace59ULL);
    // Car fire (section 15's shoot outcome, 2026-10-30) —
    // every hash verified in dev_ng AND registered in the
    // host's native index before use:
    //   TASK_DRIVE_BY 0x0e6c3a4efa9d9d35
    //     (commands_task.sch:1807; with the push-underneath
    //     flag the ped "can be left to continue driving
    //     whilst shooting" — the firing-pattern argument's
    //     zero is the game's own default drive-by pattern,
    //     commands_task.cpp:4896)
    //   IS_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK
    //     0x99d3be8c39ba34ff (commands_task.sch:1828)
    //   CLEAR_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK
    //     0xd639b91d6baf25c6 (commands_task.sch:1820)
    g_pun.driveBy = nativeIsAvailable(0x0e6c3a4efa9d9d35ULL);
    g_pun.driveByUnder = nativeIsAvailable(0x99d3be8c39ba34ffULL);
    g_pun.driveByClear = nativeIsAvailable(0xd639b91d6baf25c6ULL);
    // Spike-hit confirmation (2026-11-14): the same hash the
    // TM strip layer probes for its already-burst skip
    // (commands_vehicle.sch:1321).
    g_pun.tyreCheck = nativeIsAvailable(0xb4c63f21d1dc6c23ULL);
}

// --- The per-suspect capability model (BF1, B-21; pure) --------
// The phase ladder's speeds are gone: every suspect carries
// his own drive row, rolled at his latch from ChaseData's
// capability band (max 50f, min 20f) — so two suspects in one
// pursuit no longer drive the same three speeds on the same
// clock. The style cut reuses the shipped table's own
// boundary (33, the old phase-2 speed): a suspect whose cap
// reaches it drives reckless (786468 AVOIDCARS_RECKLESS),
// below it road-legal-ish (786469 AVOIDCARS). The burst-tyre
// speed multiplier (0.15f) applies on a strip or PIT tyre
// event. The PHASE clock itself survives — it still opens PIT
// authorization (phase 2) and the seam's escalation signal
// (phase 3) — it just no longer sets the speed.
constexpr float kPuCapSpeedMin = 20.0f;
constexpr float kPuCapSpeedMax = 50.0f;
constexpr float kPuBurstTyreMult = 0.15f;
constexpr float kPuCapStyleCut = 33.0f;
int32_t PursuitCapStyleFor(float capSpeed) {
    return capSpeed >= kPuCapStyleCut ? 786468 : 786469;
}
float PursuitDriveSpeedFor(float capSpeed, bool tyreBurst) {
    return capSpeed * (tyreBurst ? kPuBurstTyreMult : 1.0f);
}
constexpr int32_t kPuPhase2AtMs = 30000; // prep: phase 2 at 30 s
constexpr int32_t kPuPhase3AtMs = 90000; // prep: phase 3 at 90 s
int32_t PursuitPhaseAt(int32_t elapsedMs) {
    if (elapsedMs >= kPuPhase3AtMs) return 3;
    if (elapsedMs >= kPuPhase2AtMs) return 2;
    return 1;
}
// PIT effect chance by phase (P1: escalating) — judged contacts
// only, and only once authorized (phase 2+).
int32_t PursuitPitChancePct(int32_t phase) {
    return phase >= 3 ? 40 : phase == 2 ? 25 : 0;
}

// --- Pursuit levels 1-5 (prep section 2b; pure — PHASE11) -------
// AR's refinement of the 3 phases. The PHASES stay what they
// were in v1 — the suspect's drive profile (speed/style), the
// PIT authorization gate (phase 2) and, with level 5, the seam's
// escalation signal. The LEVEL is the response's escalation
// axis: it drives the roadblock composition and nothing else
// about the chase. It climbs +1 per 90 s of pursuit on the
// clock (the same 90 s beat that opens phase 3 and allows the
// first automatic block), and +1 INSTANTLY on events — officer
// down, shots fired, a block bypassed — capped at 5. It never
// falls. Consequence of AR's numbers, stated plainly: by the
// clock alone the first automatic deployment (90 s) is already
// a level-2 block; the level-1 composition exists for the
// manual row inside the first 90 s.
constexpr int32_t kPuLevelClockMs = 90000; // +1 level per 90 s
int32_t PursuitLevelAt(int32_t elapsedMs) {
    const int32_t l = 1 + elapsedMs / kPuLevelClockMs;
    return l > 5 ? 5 : l;
}
// Automatic deployment timing (AR's own values): the first
// block is allowed 90 s into the pursuit, then at most one
// deployment per 60 s. The manual row is the player's call and
// is exempt from the 90 s allowance, but a manual start also
// stamps the cadence — an automatic block never stacks right
// behind a manual one.
constexpr int32_t kPuFirstAutoMs = 90000;
constexpr int32_t kPuDeployGapMs = 60000;
// The deployment composition per level (section 2b, cumulative
// as AR writes it): L1 one car + cones · L2 two cars · L3 plus
// a spike strip at AR's 0.4 chance · L4 plus funnel blocks on
// the approach shoulders · L5 full closure — the barrier line
// fills the span beside the cars. Night deployments add two
// catalog work lights at any level (the prep's placement
// bullet), so lights are not a table column.
struct PursuitBlockComp {
    int32_t cars;    // deploying units the engine requests
    int32_t cones;   // warning-line cones before the cars
    int32_t funnel;  // angled barriers on the approach shoulders
    int32_t barriers; // line barriers filling the span (L5)
    int32_t spikePct; // spike strip chance (0 = never carried)
};
constexpr PursuitBlockComp kPuBlockComps[5] = {
    {1, 4, 0, 0, 0},  // L1: one car + cones
    {2, 4, 0, 0, 0},  // L2: two cars
    {2, 4, 0, 0, 40}, // L3: + spikes at AR's 0.4
    {2, 6, 2, 0, 40}, // L4: + funnel blocks
    {2, 6, 2, 4, 40}, // L5: full closure
};
const PursuitBlockComp& PursuitBlockCompFor(int32_t level) {
    if (level < 1) level = 1;
    if (level > 5) level = 5;
    return kPuBlockComps[level - 1];
}

// Endings (EV_PURSUIT b values; 0 = started).
constexpr int32_t kPuEndArrested = 1, kPuEndLost = 2,
                  kPuEndWrecked = 3, kPuEndGivenUp = 4;
// PF-4: death is an ending of its own — PC's end report
// tallies apprehended / killed / outstanding as separate
// columns. Death used to resolve as kPuEndWrecked; that
// value is now producerless and RESERVED (the same
// specified-but-unproduced status the callout enum carries
// for its reserved entries). Additive: no array is sized by
// the ending value and every switch over it has a default
// (P-P4 §4.4).
constexpr int32_t kPuEndDead = 5;
// Origins (EV_PURSUIT a values).
constexpr int32_t kPuOriginStop = 1, kPuOriginCallout = 2;

// The evading charge a suspect's OWN latch earns him
// (X-7): the stop funnel's latch files the fleeing-stop
// charge; every other latch files the generic evading
// charge. Pure — the filing (PursuitFileEvadingFor) and
// the boot battery read the same table.
const char* PursuitEvadingChargeName(int32_t origin) {
    return origin == kPuOriginStop ? "Fleeing Traffic Stop"
                                    : "Evading Arrest";
}
// Which durable stats counter a suspect's ending feeds
// (X-7b): his arrest is a win, his escape is a loss, his
// wreck feeds neither (the LXP12 format has no wrecked
// counter; the format is byte-stable). A termination
// feeds neither either (PF-1: GivenUp files nothing —
// PC's disengage books no outcome). Pure — the per-suspect
// filing and the boot battery read the same table.
// Returns 0 = neither, 1 = won, 2 = lost.
int32_t PursuitStatsOutcomeFor(int32_t ending) {
    switch (ending) {
        case kPuEndArrested: return 1;
        case kPuEndLost: return 2;
        default: return 0;
    }
}

// PUR-02 (multi-suspect pursuits, D1/D2): the suspect cap.
// Matches the custody registry's cap (kCustodyCap = 4), so
// every live suspect can always be claimed into custody
// without a cap collision at the seam.
constexpr int32_t kPuSuspectCap = 4;
// One suspect of the pursuit (PUR-02 D2 split): everything
// that is a property of ONE fleeing driver — his handles,
// his persona, his timers, his bail/surrender state, his
// car-fire adoption, his blip — lives here, one slot per
// suspect. Everything that is a property of the INCIDENT
// (origin, phase, level, PIT authorization, the roadblock
// engine, the panel cache) stays in PursuitState below.
struct PursuitSuspect {
    bool live = false;       // slot holds an unresolved suspect
    Ped ped = 0;
    Vehicle veh = 0;
    int32_t personaSlot = -1;
    uint32_t seed = 0;
    // The latch path that caught THIS suspect (X-7,
    // 2026-11-14): kPuOriginStop when the stop funnel
    // latched him, kPuOriginCallout when a callout chase
    // did. His evading charge is filed from THIS, never
    // from the incident's origin — g_pu.origin keeps its
    // own jobs (the D5 join gate, PUR-14, the event).
    int32_t origin = 0;
    int32_t latchedAt = 0;   // latch time (D3 longest-live rule)
    // Car fire (section 15's shoot outcome, 2026-10-30): set
    // at the stop's latch by PursuitAdoptCarFire when the
    // scenario gate resolved to the car branch — the suspect
    // fires from the moving car for this pursuit's whole life
    // (PursuitCarFireTick500 owns the drive-by task).
    bool carFire = false;
    // Car fire, observed (post-v0.9 audit fix, 2026-10-30):
    // firing actually witnessed by PursuitCarFireObserveTick
    // — the shots-fired feed line posts on this, never on
    // the adoption. The suspect's resolution reads it to
    // close the stations record when the window ends
    // unobserved.
    bool carFireShotsSeen = false;
    // Visual + stillness timers (500 ms beats).
    int32_t lastVisualAt = 0;
    int32_t stillSince = 0;   // 0 = moving
    int32_t boxedSince = 0;   // 0 = not boxed
    // PF-2: the ped-gone confirmation stamp — the game
    // time the ped was first observed not existing
    // (0 = he exists). A vanish resolves only when a
    // later beat still finds him gone.
    int32_t goneSince = 0;
    bool surrendered = false;
    bool bailed = false;      // foot mode
    bool stripHit = false;    // crossed our spike strip
    int32_t stripHitAt = 0;
    bool stripBurst = false;  // the crossing's burst confirmed
                              // by the tyre read (2026-11-14)
    int32_t slowSince = 0;    // post-strip crawl timer (bail)
    // BF1 (B-21): his own drive row (cap + style, rolled at
    // the latch) and the PIT tyre-burst flag (the strip's
    // burst rides stripBurst above).
    float capSpeed = 26.0f;
    int32_t capStyle = 786469;
    bool tyreBurst = false;
    // BF1 (B-2): latched from a passenger seat — shares the
    // driver's car and drive task, carries no blip of his
    // own; carFireIssued is his drive-by witness latch (a
    // passenger has no driving task, so the underneath query
    // reads absent for him — see PursuitCarFireTick500).
    bool passenger = false;
    bool carFireIssued = false;
    // BF1 (B-12): the on-foot exits, decided at the bail —
    // exhaustAt is the game time his run ends (0 = not
    // running); fightOnClose is the bail's 1-in-4 roll for
    // turning on the officer inside 8.5 m.
    int32_t exhaustAt = 0;
    bool fightOnClose = false;
    bool fighting = false;
    Blip blip = 0;            // red entity blip on his vehicle
};

struct PursuitState {
    bool active = false;
    int32_t origin = 0;
    // The suspects (PUR-02): fixed slots, D1 cap 4. primary
    // is the D3 primary-suspect index — the first latched
    // suspect, kept until he resolves, then the longest-live
    // remaining suspect. Tactics (roadblock frame, spike
    // placement, the PIT sampler) and the panel read the
    // primary; per-suspect accounting runs for every slot.
    PursuitSuspect suspects[kPuSuspectCap];
    int32_t primary = -1;
    int32_t startedAt = 0;
    int32_t lastBeat = 0;
    // PF-1 (PUR-14): the GivenUp trigger hygiene — the
    // off-duty and officer-dead samples at Pass 0 must hold
    // on two consecutive beats before PursuitFinish may
    // fire (the depStillBeats idiom). A genuine teardown
    // persists indefinitely and costs one beat; a one-beat
    // state flicker closes nothing. Zeroed with the state
    // at every close and start, so neither counter can leak
    // into the next pursuit.
    int32_t givenUpDutyBeats = 0;
    int32_t givenUpDeadBeats = 0;
    int32_t phase = 1;
    // Pursuit level (section 2b): the response escalation axis,
    // 1..5, climbs on the 90 s clock + instantly on events,
    // never falls. Drives the roadblock composition + panel.
    int32_t level = 1;
    int32_t shotsAt = 0; // shots-fired refractory anchor
    // Officer-down watch: crew handles seen alive (Backup
    // registry crews + the partner), so a death is reported
    // once even if Backup's supervision frees the slot first.
    // B5: crews run to 4 officers, so the watch holds 5 units
    // x 4 + the partner (21) with margin (kPuDownWatchCap).
    Ped downWatch[24] = {};
    bool downDead[24] = {};
    // PIT (P1): authorization + the contact sampler. The
    // sampler is single-target by design (D3): it reads the
    // primary suspect's vehicle.
    bool pitAuthorized = false;
    int32_t pitClean = 0;    // clean judgements this pursuit
    int32_t pitEffects = 0;  // clean PITs that drew an effect
    bool contact = false;    // the sampler is inside a contact
    float contactHead = 0;   // suspect heading at contact start
    float contactSpeed = 0;  // suspect speed at contact start
    int32_t contactAt = 0;
    int32_t lastJudgedAt = 0; // judgement cooldown anchor
    // Spike strip tactic (TM strip, pursuit-owned registration).
    int32_t stripStage = 0;   // 0 none, 1 loading, 2 placed
    int32_t stripDeadline = 0;
    Object stripObj = 0;
    Blip stripBlip = 0;       // blip variety N4 (2026-11-14):
                              // the deployed strip's map mark
    // Roadblock deployment (section 2b — ONE engine, two
    // triggers; replaces the v1 pursuit-crewed block wholesale).
    // The deploying units are Backup-registry units tracked by
    // SLOT (never handles the pursuit spawned); the composition
    // props are TM placed props tracked by HANDLE here and
    // flagged pursuit-owned in the placed set. Cleanup walks
    // both lists — see PursuitDeployCleanup (flaw register
    // L-01: this record IS the registry the audit asked for).
    int32_t depStage = 0; // 0 none, 1 rolling (units requested),
                          // 2 deployed (block set), 3 resolved
                          // (outcome posted, awaiting range)
    int32_t depAt = 0;    // deployment start (timeouts)
    int32_t depLevel = 1; // composition level snapshot
    int32_t depSlot[2] = {-1, -1}; // Backup registry slots
    int32_t depCarsWant = 0;
    int32_t depCarsSet = 0; // units reported OnScene
    float depX = 0, depY = 0, depZ = 0, depH = 0; // block frame
    Blip depBlip = 0;       // blip variety N5 (2026-11-14):
                            // the block point's own mark, from
                            // deployment until the cleanup
    bool depSpike = false;  // the composition carries a strip
    Object depStripObj = 0; // the composition's strip prop
    Object depProps[16] = {}; // placed composition props
    int32_t depPropCount = 0;
    // Prop models REQUEST_MODEL'd by PursuitDeployStart and
    // not yet released (bitmask: 1 cone, 2 barrier, 4 strip,
    // 8 work light) — set at request time, cleared at release
    // by PursuitDeployReleaseModels, so every deployment exit
    // (success / fail / finish / bypass / stand-down / bail)
    // pairs exactly the requests it made (audit D-F06).
    uint32_t depReqModels = 0;
    bool depApproach = false; // suspect entered the corridor
    bool depHit = false, depBypass = false, depSpiked = false;
    int32_t depStillBeats = 0; // hit-stop sustain counter
    int32_t lastDeployAt = 0;  // cadence stamp (0 = none yet)
    // Panel cache (rebuilt on beats; drawn per frame). The
    // title names the PRIMARY suspect; the status line
    // carries the live-suspect count when more than one
    // suspect is live (PUR-02 build shape: the count rides
    // the existing line, no new surface).
    char panelTitle[80]{};
    char panelLine[112]{};
};
PursuitState g_pu;
// The outcome mailbox the Callouts scene machine consumes
// (0 = none / still running; else the kPuEnd* that closed it).
int32_t g_puOutcome = 0;

// The non-stop half of the graveyard's live-handle guard
// (BlipHandleIsLive, defined with the stop block; audit
// J-01): every other live blip handle the tree can hold —
// station blips, checkpoint home + temporary blips,
// custody entry blips, the transport unit blip, tools
// captures + the flag mirror + the ALPR alert blip, the
// callout scene + pre-latch flee blips, backup unit + partner
// blips, the pursuit suspect blips, and the blip-variety
// additions (2026-11-14): the pursuit's spike + roadblock
// marks, the service responder's blip and the duty car's. A parked handle recycled into any of these
// is a stale condemnation, exactly as for the stop's own
// blips. Plain handle compares only: the janitor runs this
// on its cadence, never per frame.
bool BlipHandleIsLiveOther(Blip h) {
    if (!h) return false;
    for (int32_t i = 0; i < kStationCount; ++i)
        if (h == g_stationBlips[i]) return true;
    for (int32_t i = 0; i < 2; ++i)
        if (h == g_chkHome.blip[i]) return true;
    if (h == g_chk.blip) return true;
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (h == g_custody[i].blip) return true;
    if (h == g_ptx.blip) return true;
    for (int32_t i = 0; i < kToolsCaptureCap; ++i)
        if (h == g_tools.captures[i].blip) return true;
    if (h == g_tools.flagBlip) return true;
    if (h == g_tools.alertBlip) return true;
    if (h == g_co.scene.blip) return true;
    if (h == g_co.scene.fleeBlip) return true;
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        if (h == g_bk.units[i].blip) return true;
    if (h == g_bk.partnerBlip) return true;
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (h == g_pu.suspects[i].blip) return true;
    if (h == g_pu.stripBlip) return true;
    if (h == g_pu.depBlip) return true;
    if (h == g_svc.blip) return true;
    if (h == g_dutyCarBlip) return true;
    return false;
}

// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): the live-blip census — see the
// backup_pursuit.h declaration. Mirrors BlipHandleIsLiveOther's
// handle list exactly (the tree's own live-blip definition),
// one " handle:sprite" entry per live blip. Read-only: an
// existence check + a sprite read per handle, nothing drawn
// or removed.
void BlipLiveCensus(StrBuf& list, int32_t& count) {
    auto add = [&list, &count](Blip h) {
        if (!h || !HUD::DOES_BLIP_EXIST(h)) return;
        ++count;
        list.Add(" ");
        list.Num(int32_t(h));
        list.Add(":");
        list.Num(HUD::GET_BLIP_SPRITE(h));
    };
    for (int32_t i = 0; i < kStationCount; ++i)
        add(g_stationBlips[i]);
    for (int32_t i = 0; i < 2; ++i)
        add(g_chkHome.blip[i]);
    add(g_chk.blip);
    for (int32_t i = 0; i < kCustodyCap; ++i)
        add(g_custody[i].blip);
    add(g_ptx.blip);
    for (int32_t i = 0; i < kToolsCaptureCap; ++i)
        add(g_tools.captures[i].blip);
    add(g_tools.flagBlip);
    add(g_tools.alertBlip);
    add(g_co.scene.blip);
    add(g_co.scene.fleeBlip);
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        add(g_bk.units[i].blip);
    add(g_bk.partnerBlip);
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        add(g_pu.suspects[i].blip);
    add(g_pu.stripBlip);
    add(g_pu.depBlip);
    add(g_svc.blip);
    add(g_dutyCarBlip);
}

// Contact exclusion (the doctrine): the pursuit's suspects
// and their cars are never contact candidates — the pursuit
// owns them (PUR-02: every live suspect, not just one).
bool PursuitPedOwned(Ped ped) {
    if (!ped || !g_pu.active) return false;
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (g_pu.suspects[i].live && g_pu.suspects[i].ped == ped)
            return true;
    return false;
}
bool PursuitVehOwned(Vehicle veh) {
    if (!veh || !g_pu.active) return false;
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (g_pu.suspects[i].live && g_pu.suspects[i].veh == veh)
            return true;
    return false;
}

bool PursuitActive() { return g_pu.active; }
// Merged display (2026-11-15): see backup_pursuit.h — the
// panel's standing test and row accessors for the merged
// block the callout side draws when both surfaces are live.
bool PursuitPanelStanding() {
    return g_pu.active && g_pu.panelTitle[0] != 0;
}
const char* PursuitPanelTitleText() { return g_pu.panelTitle; }
const char* PursuitPanelLineText() { return g_pu.panelLine; }
int32_t PursuitOutcome() { return g_puOutcome; }
int32_t PursuitNow() { return MISC::GET_GAME_TIMER(); }
int32_t PursuitRand(int32_t lo, int32_t hi) {
    if (!g_sn.randomInt) return lo;
    return MISC::GET_RANDOM_INT_IN_RANGE(lo, hi);
}
float PursuitDist2D(Vector3 a, Vector3 b) {
    const float dx = a.x - b.x, dy = a.y - b.y;
    return DoorSqrt(dx * dx + dy * dy);
}
// --- Suspect slots (PUR-02) -------------------------------------
// The slot decisions as pure functions over a suspect array,
// so the boot battery (PursuitMultiSelfTest) can pin them
// without a live pursuit: the free-slot pick (D1/D5 joins)
// and the D3 primary rule — the current primary holds while
// he is live; on his resolution the longest-live remaining
// suspect (earliest latchedAt, lowest slot on a tie) takes
// over; -1 when no suspect is live.
int32_t PursuitFreeSlotIn(const PursuitSuspect* s, int32_t n) {
    for (int32_t i = 0; i < n; ++i)
        if (!s[i].live) return i;
    return -1;
}
int32_t PursuitPickPrimaryIn(const PursuitSuspect* s, int32_t n,
                             int32_t current) {
    if (current >= 0 && current < n && s[current].live)
        return current;
    int32_t best = -1;
    for (int32_t i = 0; i < n; ++i) {
        if (!s[i].live) continue;
        if (best < 0 || s[i].latchedAt < s[best].latchedAt)
            best = i;
    }
    return best;
}
int32_t PursuitLiveCount() {
    int32_t n = 0;
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (g_pu.suspects[i].live) ++n;
    return n;
}
int32_t PursuitFindSuspect(Ped ped) {
    if (!ped) return -1;
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (g_pu.suspects[i].live && g_pu.suspects[i].ped == ped)
            return i;
    return -1;
}
// The D3 primary suspect. Callers establish the pursuit is
// active with a live primary first (the tick's invariant:
// primary is re-picked at every resolution, so it names a
// live suspect whenever any suspect is live).
PursuitSuspect& PursuitPrimaryRef() {
    return g_pu.suspects[g_pu.primary];
}
// The suspect drive task for the current phase (re-issued on
// phase change, after a swerve, and at the bail/surrender
// recoveries — never per beat). PUR-02: issued per suspect;
// the phase profile is the pursuit's, shared.
void PursuitDriveIssueFor(PursuitSuspect& s) {
    PursuitState& u = g_pu;
    if (!u.active || !s.live || s.bailed || s.surrendered)
        return;
    if (!s.ped || !s.veh) return;
    if (!ENTITY::DOES_ENTITY_EXIST(s.ped) ||
        !ENTITY::DOES_ENTITY_EXIST(s.veh))
        return;
    if (!g_sn.driveWander) return;
    // BF1 (B-21): his own row — the incident phase no longer
    // sets the speed.
    TASK::TASK_VEHICLE_DRIVE_WANDER(
        s.ped, s.veh,
        PursuitDriveSpeedFor(s.capSpeed,
                             s.stripBurst || s.tyreBurst),
        s.capStyle);
}
void PursuitDriveIssue() {
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (g_pu.suspects[i].live)
            PursuitDriveIssueFor(g_pu.suspects[i]);
}
// Units the seam currently fields for this pursuit (the panel's
// count): the pursuit-flagged hunters plus any roadblock
// deployment units standing in the registry (they are the
// pursuit's units on scene, tracked by slot — section 2b).
int32_t PursuitUnitCount() {
    int32_t n = 0;
    for (int32_t i = 0; i < kBkSlotCount; ++i)
        if (g_bk.units[i].used && g_bk.units[i].pursuit) ++n;
    for (int32_t s = 0; s < 2; ++s) {
        const int32_t slot = g_pu.depSlot[s];
        if (slot >= 0 && slot < kBkSlotCount &&
            g_bk.units[slot].used && !g_bk.units[slot].pursuit)
            ++n;
    }
    return n;
}
// The seam's escalation signal: phase 3 desperation (v1's rule)
// OR a level-5 response (section 2b — a shots-driven level 5 is
// the patch's "shots fired" air-join trigger in level clothing).
bool PursuitSeamEscalated() {
    return g_pu.phase >= 3 || g_pu.level >= 5;
}
int32_t PursuitCustodyOf(Ped ped) {
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree &&
            g_custody[i].ped == ped)
            return i;
    return -1;
}

// --- Start (both latch points funnel here) ------------------------
// The panel title for one suspect: model name + plate. Built
// at his latch when he is the primary, and rebuilt for the
// new primary at a D3 handover.
void PursuitBuildTitle(PursuitSuspect& s) {
    StrBuf t;
    t.Add("PURSUIT - ");
    const uint32_t model =
        uint32_t(ENTITY::GET_ENTITY_MODEL(s.veh));
    const char* name = VehicleModelName(model);
    if (name) t.Add(name);
    else { t.Add("vehicle "); t.Hex(model); }
    char plate[16]{};
    ProbeCompNatives();
    if (VehPlateOf(s.veh, plate, 16)) {
        t.Add("  ");
        t.Add(plate);
    }
    CalloutStrCpy(g_pu.panelTitle,
                  int32_t(sizeof(g_pu.panelTitle)), t.buf);
}
// A suspect blip's face by his rank (blip variety, 2026-11-14
// — docs/BLIP-VARIETY-PROPOSAL.md Part C): the PRIMARY wears
// the wanted star (58), flashing — flash is reserved for "act
// on this now"; secondaries wear the proven dot (1), steady.
// (2026-11-15: secondaries wore the criminal-player face, 54
// — the big red square StarkillerVv disliked.) Red family
// for both, as the shipped mark was.
// Called at the latch (the fresh start names slot 0 primary
// before latching; a join is never primary) and again for the
// new primary at a D3 handover — event seams only, never per
// frame.
void PursuitSuspectBlipFace(PursuitSuspect& s, bool primary) {
    if (!s.blip) return;
    BlipSetSprite(s.blip, primary ? 58 : 1); // CRIM_WANTED /
                                              // proven dot (was
                                              // CRIM_PLAYER 54)
    if (g_sn.blipColour) HUD::SET_BLIP_COLOUR(s.blip, 1);
    ProbeCustodyNatives();
    if (g_cun.blipFlashes) HUD::SET_BLIP_FLASHES(s.blip, primary);
}

// Latch one suspect into a slot (the per-suspect half of the
// start, shared by the fresh latch and a PUR-02 join): his
// persona (the same Gate C validation the singleton latch
// ran), his timers, the collision records his car needs,
// his drive on his OWN capability row (BF1, B-21), and his
// blip — unless withBlip is false (a passenger shares the
// driver's car, and the driver's mark already names it).
void PursuitLatchSuspect(int32_t slot, Ped ped, Vehicle veh,
                         int32_t personaSlot, int32_t now,
                         int32_t origin, bool withBlip) {
    PursuitSuspect& s = g_pu.suspects[slot];
    s = PursuitSuspect{};
    s.live = true;
    s.ped = ped;
    s.veh = veh;
    s.origin = origin;
    s.latchedAt = now;
    // BF1 (B-21): his own drive row — the cap is rolled
    // 20–50 m/s (ChaseData) at the latch, the style follows
    // the cut.
    s.capSpeed = kPuCapSpeedMin + float(PursuitRand(0, 31));
    s.capStyle = PursuitCapStyleFor(s.capSpeed);
    s.lastVisualAt = now;
    s.personaSlot = personaSlot;
    if (s.personaSlot < 0)
        s.personaSlot = PersonaEnsureSlot(int32_t(ped));
    if (s.personaSlot >= 0 && s.personaSlot < 16) {
        const PersonaRec& ps = g_core.personas[s.personaSlot];
        // G-06/07 Gate C (2026-10-28 gameplay audit): the
        // slot must be the SUSPECT's own record — the
        // StopCountStopped validation — whether it was handed
        // from the stop or ensured here, so a recycled slot
        // can never seed this pursuit with another person's
        // identity. A mismatch leaves s.seed 0, the existing
        // no-persona degradation.
        if (ps.used && ps.ped == s.ped) s.seed = ps.seed;
    }
    // The roadblock hit test reads collision records on the
    // suspect car: enable them at the latch (dev_ng's stated
    // prerequisite for HAS_ENTITY_COLLIDED_WITH_ANYTHING).
    if (g_pun.recordsColl)
        ENTITY::SET_ENTITY_RECORDS_COLLISIONS(veh, true);
    // Adopt the drive on the phase profile (the stop flee
    // already wanders at 30 / AVOIDCARS — the re-issue onto
    // the profile is the handover; a callout flee starts
    // here; a join adopts the pursuit's CURRENT phase).
    PursuitDriveIssueFor(s);
    // Suspect blip: red entity blip on the vehicle (removed
    // through the stop's verified remover at his ending),
    // faced by his rank (blip variety, 2026-11-14): the
    // primary's wanted star flashes, a joiner's criminal face
    // stands steady. A passenger carries none — his car
    // already wears the driver's mark.
    if (withBlip && g_sn.blipAdd) {
        s.blip = HUD::ADD_BLIP_FOR_ENTITY(veh);
        if (s.blip) BlipGraveyardForget(s.blip);
        if (s.blip)
            PursuitSuspectBlipFace(s, slot == g_pu.primary);
    }
}
// BF1 (B-2): the passenger's armed roll — PC's 1-in-4
// (HotPursuit/ChaseData). Pure: the draw is 0..3, armed only
// on 0.
bool PursuitPassengerArmed(int32_t roll0to3) {
    return roll0to3 == 0;
}
// BF1 (B-2): the pursuit's second ped — at the fresh latch,
// read the latched vehicle's passenger seats (0..2) and seat
// each occupied passenger in his own suspect slot on the
// SAME vehicle, same origin. The passenger shares the
// driver's car and drive task, carries no blip of his own
// (the driver's mark already names the car), and is
// counted/filed/wanted-written per suspect like the driver
// (PursuitFileSuspectEnding runs per slot). The bail bails
// both: every bail trigger is per suspect and reads the
// shared vehicle, so the passenger's leg fires on the same
// wreck/pin/strip the driver's does. An armed passenger (the
// 1-in-4 roll) carries a Micro SMG and fires the stop's
// drive-by shape from the car; an unarmed one just rides.
void PursuitLatchPassengers(Vehicle veh, int32_t now,
                            int32_t origin) {
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) return;
    ProbeStopNatives();
    if (!g_p2n.seatPed) return;
    const Ped driver =
        VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1, false);
    for (int32_t seat = 0; seat < 3; ++seat) {
        const Ped occ =
            VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, seat, false);
        if (!occ || occ == driver) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(occ)) continue;
        if (PursuitFindSuspect(occ) >= 0) continue;
        const int32_t slot = PursuitFreeSlotIn(g_pu.suspects,
                                               kPuSuspectCap);
        if (slot < 0) break;
        PursuitLatchSuspect(slot, occ, veh, -1, now, origin,
                            false);
        PursuitSuspect& p = g_pu.suspects[slot];
        p.passenger = true;
        if (PursuitPassengerArmed(PursuitRand(0, 4))) {
            ProbeStopNatives();
            if (g_sn.giveWeapon)
                WEAPON::GIVE_WEAPON_TO_PED(occ, 0x13532244u,
                                           250, false, true);
            p.carFire = true;
        }
        StopLogCp("pursuit: passenger latched");
    }
}
bool PursuitStart(Ped ped, Vehicle veh, int32_t origin,
                  int32_t personaSlot) {
    if (!ped || !veh) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(ped) ||
        !ENTITY::DOES_ENTITY_EXIST(veh))
        return false;
    if (g_pu.active) {
        // PUR-02 join (D5, same-scene flee only): a latch
        // against the LIVE pursuit joins it — never starts a
        // second one — when the origin matches (origin is
        // per-pursuit precisely so a stop-born pursuit can
        // never adopt a callout-born suspect, or the reverse:
        // the two latch families stay separate scenes), the
        // pair is not already latched, and a slot is free.
        // Every refusal is the singleton refusal's exact
        // behaviour: the caller leaves a plain unlatched flee.
        if (origin != g_pu.origin) return false;
        if (PursuitFindSuspect(ped) >= 0) return false;
        const int32_t slot = PursuitFreeSlotIn(g_pu.suspects,
                                               kPuSuspectCap);
        if (slot < 0) return false;
        ProbePursuitNatives();
        ProbeStopNatives();
        ProbeCalloutNatives();
        PursuitStatsAdopt();
        PursuitLatchSuspect(slot, ped, veh, personaSlot,
                            PursuitNow(), origin, true);
        // PF-6 (the BF1 join gap): the fresh branch latches
        // the car's passengers as suspects on the same latch
        // (below); the join branch never did — a joined
        // suspect's passengers were never latched, never
        // counted, and had no pursuit endings at all, while
        // the same car's occupants at a fresh start are full
        // suspects. PC's membership is per-Ped. One call; it
        // degrades at the cap exactly as a fresh latch does
        // (it breaks when no slot is free, so a join into a
        // nearly full pursuit latches the driver and skips
        // the passengers).
        PursuitLatchPassengers(veh, PursuitNow(), origin);
        // A join is not a new pursuit: no started count, no
        // EV_PURSUIT start event, no clock/phase reset — the
        // incident's shared state stands. The panel title
        // keeps naming the primary; the join is feed + log.
        g_stationLogDirty = true;
        StopLogCp("pursuit: suspect joined - multi-suspect");
        Notify("Another suspect joins the pursuit");
        return true;
    }
    ProbePursuitNatives();
    ProbeStopNatives();
    ProbeCalloutNatives();
    PursuitStatsAdopt();
    g_pu = PursuitState{};
    PursuitState& u = g_pu;
    u.active = true;
    u.origin = origin;
    const int32_t now = PursuitNow();
    u.startedAt = now;
    u.lastBeat = now;
    u.phase = 1;
    u.primary = 0;
    g_puOutcome = 0;
    PursuitLatchSuspect(0, ped, veh, personaSlot, now, origin,
                        true);
    // BF1 (B-2): the car's passengers join as suspects on
    // the same latch.
    PursuitLatchPassengers(veh, now, origin);
    // The Backup seam goes live: joins, capability pool and the
    // air rule are Backup's; the escalation flag rides phase 3.
    // PUR-02: the seam's pair is the PRIMARY suspect's —
    // Backup hunts one pair, and D3 names it.
    BackupSetPursuit(true, ped, veh, false);
    // Panel title: the primary's model name + plate.
    PursuitBuildTitle(u.suspects[0]);
    if (g_pursuitStore) {
        g_pursuitStore->data.pursuits += 1;
        PursuitStatsSave();
    }
    g_pursuitLog.started += 1;
    g_stationLogDirty = true;
    PushEvent(LxApi::EV_PURSUIT, origin, 0);
    Notify("Vehicle pursuit - suspect fleeing");
    return true;
}
bool PursuitStartFromStop(Ped ped, Vehicle veh,
                          int32_t personaSlot) {
    const bool ok = PursuitStart(ped, veh, kPuOriginStop,
                                 personaSlot);
    // A stop-born pursuit adopts the stop's backup units: the
    // fled StopEnd deferred their dismissal to this verdict, and
    // a taken latch transfers their context to the pursuit
    // instead of dismissing them.
    if (ok) BackupStopTransferToPursuit();
    return ok;
}
bool PursuitStartFromCallout(Ped ped, Vehicle veh) {
    return PursuitStart(ped, veh, kPuOriginCallout, -1);
}
// The shoot outcome's car-fire hand-over (section 15's
// addition, 2026-10-30): the stop resolved its gate to the
// car branch and this pursuit latched on the fleeing pair —
// mark the adoption so PursuitCarFireTick500 runs the fire
// for the pursuit's life. The mark lives IN the adoption
// state (no parallel tracker): validated against the live
// pursuit's suspect, and it dies with the state reset at
// every ending. An unprobed drive-by set is named in the log
// at adoption — the suspect then simply never fires.
void PursuitAdoptCarFire(Ped ped) {
    if (!g_pu.active) return;
    const int32_t idx = PursuitFindSuspect(ped);
    if (idx < 0) return;
    g_pu.suspects[idx].carFire = true;
    ProbePursuitNatives();
    if (!g_pun.driveBy || !g_pun.driveByUnder || !g_pun.driveByClear)
        StopLogCp("pursuit: car fire adopted but drive-by "
                  "unprobed - suspect will not fire");
}
// The standoff's crew watch (section 15's addition): is the
// partner or any Backup registry crew member shooting right
// now? The crew set is Backup's own (the BackupPedOwned
// scan's population), so the scan lives here.
bool BackupCrewShooting(Ped& outShooter) {
    outShooter = 0;
    ProbePursuitNatives();
    if (!g_pun.shooting) return false;
    if (g_bk.partnerPed &&
        ENTITY::DOES_ENTITY_EXIST(g_bk.partnerPed) &&
        PED::IS_PED_SHOOTING(g_bk.partnerPed)) {
        outShooter = g_bk.partnerPed;
        return true;
    }
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& u = g_bk.units[i];
        if (!u.used) continue;
        for (int32_t ord = 0; ord < 4; ++ord) {
            const Ped o = BackupUnitOfficer(u, ord);
            if (o && ENTITY::DOES_ENTITY_EXIST(o) &&
                PED::IS_PED_SHOOTING(o)) {
                outShooter = o;
                return true;
            }
        }
    }
    return false;
}

// --- Records writes (prep section 4) ------------------------------
// The evading charge, found by name in the Lucianboi pack like
// the callouts' citations: a stop-born pursuit files "Fleeing
// Traffic Stop", a callout-born one "Evading Arrest". Filed
// through RecFileCharge, which ensures the durable record and
// pushes EV_CHARGE_FILED itself.
int32_t PursuitFindCharge(const char* sub) {
    for (int32_t i = 0; i < kClChargeCount; ++i)
        if (CalloutNameHas(kClCharges[i].name, sub)) return i;
    return -1;
}
// The write-path persona force (extended scan X-4,
// 2026-11-14): at latch the suspect's persona was only
// RESERVED when not already generated, and the reserved
// record's seed stayed 0 behind the latch's Gate-C copy —
// a pursuit-first suspect's evading charge and durable
// wanted degraded silently (the live wanted landed; the
// charge file and the durable record did not). The two
// writers below ensure-AND-generate before writing and
// refresh the suspect's cached slot + seed from the
// generated record (Gate C preserved: used, ready, ped).
// The latch and the per-tick re-resolve keep the lazy form.
void PursuitForceSuspectPersona(PursuitSuspect& s) {
    if (!s.ped) return;
    const int32_t slot = PersonaEnsureGenerated(int32_t(s.ped));
    if (slot < 0) return;
    const PersonaRec& ps = g_core.personas[slot];
    if (ps.used && ps.ready && ps.ped == int32_t(s.ped)) {
        s.personaSlot = slot;
        s.seed = ps.seed;
    }
}
void PursuitFileEvadingFor(PursuitSuspect& s) {
    PursuitForceSuspectPersona(s);
    if (!s.seed) {
        StopLogCp("pursuit: evading charge skipped (no persona)");
        return;
    }
    // X-7: the charge follows THIS suspect's latch
    // (s.origin), not the incident's — a joiner is filed
    // for the encounter that actually produced him.
    const char* want = PursuitEvadingChargeName(s.origin);
    const int32_t idx = PursuitFindCharge(want);
    if (idx >= 0 && !RecFileCharge(s.seed, idx))
        StopLogCp("pursuit: evading charge not filed (no docket capacity)");
}
// The lost/given-up wanted write: the live persona AND the
// durable record, so the computer and ALPR meet a wanted man
// (and a wanted plate story) next time (prep section 4: the
// vehicle/person records keep their wanted flags).
void PursuitWriteWantedFor(PursuitSuspect& s) {
    PursuitForceSuspectPersona(s);
    if (s.personaSlot >= 0 && s.personaSlot < 16) {
        PersonaRec& ps = g_core.personas[s.personaSlot];
        // G-06/07 Gate C (2026-10-28 gameplay audit): the
        // live wanted write re-validates the slot against the
        // suspect at write time — a recycled slot must never
        // mark another person's live persona wanted. (The
        // durable half below keys on s.seed, a value copied
        // under the same validation at start / re-resolve.)
        if (ps.used && ps.ready && ps.ped == s.ped)
            ps.wanted = 1;
    }
    if (s.seed) {
        PersonaRec* live = RecLivePersona(s.seed);
        const int32_t ri =
            RecEnsure(s.seed, live ? live->gender : 0);
        if (ri >= 0) {
            g_recPersons[ri].wanted = 1;
            RecPersonsSave();
        }
    } else {
        // X-4: the durable half used to skip silently here;
        // a genuine no-persona failure now says so, like the
        // charge writer above.
        StopLogCp("pursuit: wanted write skipped (no persona)");
    }
}
// SF-1 (stops audit F-4): the UNLATCHED variants of the two
// writers above, for a fleeing driver no pursuit slot holds
// — a stop-born flee whose latch was refused (a callout
// pursuit live, the pair already latched, no free slot).
// On PC the case cannot exist: the flee conversion always
// builds the chase and the booking is inseparable from the
// flee (T-11). Here the refusal exists because origins and
// slots can conflict, so the booking must not depend on the
// latch succeeding. The writers touch only ped / personaSlot
// / seed / origin, so a stack suspect record carries the
// flee: the X-4 persona force inside each writer fills the
// slot + seed from the generated record (Gate C preserved),
// and the charge follows the stop origin — "Fleeing Traffic
// Stop" — exactly as a stop latch's own filing would name it.
void PursuitFileEvadingUnlatched(Ped ped, int32_t personaSlot) {
    PursuitSuspect tmp;
    tmp.ped = ped;
    tmp.personaSlot = personaSlot;
    tmp.origin = kPuOriginStop;
    PursuitFileEvadingFor(tmp);
}
void PursuitWriteWantedUnlatched(Ped ped, int32_t personaSlot) {
    PursuitSuspect tmp;
    tmp.ped = ped;
    tmp.personaSlot = personaSlot;
    tmp.origin = kPuOriginStop;
    PursuitWriteWantedFor(tmp);
}
// BF1 (B-3): the proximity gate for the surrender claim —
// the custody verb range (custody.cpp kCustodyRange), read
// against the player officer or any backup officer on scene.
constexpr float kPuClaimRange = 3.0f;
bool PursuitClaimInRange(const PursuitSuspect& s) {
    if (!s.ped || !ENTITY::DOES_ENTITY_EXIST(s.ped))
        return false;
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(s.ped, true);
    Ped officer = 0;
    if (PlayerReady(officer) && officer &&
        ENTITY::DOES_ENTITY_EXIST(officer)) {
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        if (PursuitDist2D(sp, op) <= kPuClaimRange) return true;
    }
    // A backup officer on scene counts too: the partner,
    // then the registry crews.
    if (g_bk.partnerPed &&
        ENTITY::DOES_ENTITY_EXIST(g_bk.partnerPed)) {
        Vector3 pp = ENTITY::GET_ENTITY_COORDS(g_bk.partnerPed,
                                                true);
        if (PursuitDist2D(sp, pp) <= kPuClaimRange) return true;
    }
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        const BackupUnit& un = g_bk.units[i];
        if (!un.used) continue;
        for (int32_t ord = 0; ord < 4; ++ord) {
            const Ped o = BackupUnitOfficer(un, ord);
            if (!o || !ENTITY::DOES_ENTITY_EXIST(o)) continue;
            Vector3 op = ENTITY::GET_ENTITY_COORDS(o, true);
            if (PursuitDist2D(sp, op) <= kPuClaimRange)
                return true;
        }
    }
    return false;
}
// The surrender / custody completion: the Callouts scene-arrest
// recipe verbatim (claim + handcuffs + hands up + EV_ARRESTED),
// with pursuit retry semantics — a full custody table leaves
// the suspect in the surrender state and the next beat retries,
// rather than ending the pursuit unclaimed.
bool PursuitClaimSuspect(PursuitSuspect& s) {
    if (!s.ped || !ENTITY::DOES_ENTITY_EXIST(s.ped)) return false;
    // BF1 (B-3): no remote arrests — the claim fires only
    // when the officer (or a backup officer) is within the
    // custody verb range of the suspect. Out of range the
    // beat retries, as today, and the suspect waits,
    // hands-up, until the officer walks up.
    if (!PursuitClaimInRange(s)) return false;
    if (PursuitCustodyOf(s.ped) >= 0) {
        // G-13 (the callout verb's sibling seam): an existing
        // entry counts only if it IS arrested — a detained
        // entry upgrades through CustodyArrest's own path,
        // and a blocked entry returns false, so the standing
        // retry contract leaves the suspect surrendered and
        // the next beat tries again.
        Ped officer = 0;
        PlayerReady(officer);
        const int32_t outcome = CustodyUpgradeArrest(s.ped, officer);
        return outcome == kCustArrestUpgraded ||
               outcome == kCustArrestAlready;
    }
    // An arrest claim, like every other claim site: this
    // function sets the handcuffs, plays the cuffing beat and
    // posts EV_ARRESTED — the entry's base is kCustArrested, so
    // the arrest leg presents the cuffs and transport / route /
    // cells treat the pursuit prisoner as arrested.
    const int32_t idx = CustodyClaim(s.ped, kCustArrested);
    if (idx < 0) return false;
    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(s.ped, true);
    if (g_cun.handsUp) {
        Ped officer = 0;
        if (PlayerReady(officer))
            TASK::TASK_HANDS_UP(s.ped, 3000, officer, -1, 0);
    }
    PushEvent(LxApi::EV_ARRESTED, int32_t(s.ped), 1);
    CustodyFeedName("Arrested ", &g_custody[idx], s.ped);
    CustodyLog("arrest", &g_custody[idx], s.ped);
    return true;
}

// --- Tactic cleanups ------------------------------------------------
// The spike strip is a TM placed prop with the pursuit owner
// flag (scene saves skip it); delete it by handle, exactly as
// CalloutEndScene walks its props.
void PursuitStripCleanup() {
    PursuitState& u = g_pu;
    StopRemoveBlip(u.stripBlip); // blip variety N4: the mark
                                 // retires with the strip
    if (u.stripObj) {
        for (int32_t j = 0; j < g_tm.placedCount; ++j) {
            if (g_tm.placed[j].obj == u.stripObj) {
                TmDeletePlacedAt(j);
                break;
            }
        }
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kTmStripModel);
        // The outcome loop closes in the log (2026-11-14):
        // a strip that stood down uncrossed says so, so a
        // request's whole story — requested, deployed, hit
        // or retired unused — is readable after the chase.
        bool anyHit = false;
        for (int32_t i = 0; i < kPuSuspectCap; ++i)
            if (g_pu.suspects[i].stripHit) anyHit = true;
        StopLogCp(anyHit ? "pursuit: spike retired - was hit"
                         : "pursuit: spike retired - no hit");
    }
    u.stripObj = 0;
    u.stripStage = 0;
}
// Release the deployment's requested prop models exactly
// once (defined with the roadblock engine below, where the
// model constants live; audit D-F06).
void PursuitDeployReleaseModels();
// The roadblock deployment's cleanup (section 2b) — the walk
// the flaw register's L-01 asked for. Everything a deployment
// creates is one of exactly two kinds, and both die here:
//   (a) composition props — TM placed props, deleted by handle
//       through TmDeletePlacedAt (their speed zones go first,
//       the TM rule), found via the depProps[] handle list;
//   (b) deploying units — Backup-registry units, dismissed
//       through the registry's own exit (BackupDismissUnit:
//       crew re-boards, drives off, releases at range); a unit
//       Backup already freed (crew down, teardown) is skipped
//       by the used check.
// The deployment path contains NO direct CREATE_VEHICLE /
// CREATE_PED of its own (the v1 pursuit-crewed spawn is gone),
// so no third kind of entity exists to orphan. This runs from
// the endings funnel (every ending), from the bypass despawn,
// from the deployment's own failure paths, and from the bail
// G-03 (2026-10-28 gameplay audit): the Traffic Manager's
// clear paths (Clear Scene, Delete Last, and the clear inside
// every scene load) delete pursuit-owned props like any
// others; this is their notification, called by TmClearSet /
// TmDeleteLast whenever a clear took at least one
// pursuit-flagged entry. TM deletion destroys the entity, so
// existence is the trust test: drop every stored handle that
// no longer names a live object — the deployment's prop list,
// its strip, and the manual strip — before any outcome watch
// can read one. The deployment itself is NOT ended here: the
// cars and the stage stand, exactly as a strip that never
// streamed in leaves them; only the stale handles go.
void PursuitTmPropsCleared() {
    PursuitState& u = g_pu;
    int32_t w = 0;
    for (int32_t i = 0; i < u.depPropCount; ++i) {
        const Object obj = u.depProps[i];
        if (obj && ENTITY::DOES_ENTITY_EXIST(obj))
            u.depProps[w++] = obj;
    }
    u.depPropCount = w;
    if (u.depStripObj && !ENTITY::DOES_ENTITY_EXIST(u.depStripObj))
        u.depStripObj = 0;
    if (u.stripObj && !ENTITY::DOES_ENTITY_EXIST(u.stripObj)) {
        u.stripObj = 0;
        if (u.stripStage == 2) u.stripStage = 0;
    }
}
// path (audit B-05: PursuitBail reaches it too, so a bail
// mid-deployment cleans up at the bail, not at pursuit end).
void PursuitDeployCleanup() {
    PursuitState& u = g_pu;
    // Blip variety N5: the block point's mark retires with the
    // deployment, on every exit — including a stage-0 arrival
    // here (a bare handle check, before the early return).
    StopRemoveBlip(u.depBlip);
    // The requested prop models go back on EVERY exit that
    // reaches this funnel, success or not (audit D-F06): the
    // release is flag-gated, so a deployment whose props were
    // already placed (and released) by PursuitDeployPlaceProps
    // releases nothing twice.
    PursuitDeployReleaseModels();
    if (u.depStage == 0) return;
    for (int32_t i = 0; i < u.depPropCount; ++i) {
        const Object obj = u.depProps[i];
        if (!obj) continue;
        for (int32_t j = 0; j < g_tm.placedCount; ++j) {
            if (g_tm.placed[j].obj == obj) {
                TmDeletePlacedAt(j);
                break;
            }
        }
    }
    u.depPropCount = 0;
    u.depStripObj = 0;
    for (int32_t s = 0; s < 2; ++s) {
        const int32_t slot = u.depSlot[s];
        if (slot >= 0 && slot < kBkSlotCount &&
            g_bk.units[slot].used && g_bk.units[slot].roadblock)
            BackupDismissUnit(slot, false);
        u.depSlot[s] = -1;
    }
    u.depStage = 0;
    u.depCarsSet = 0;
    u.depCarsWant = 0;
}

// --- Endings (prep section 4; every one writes stats/records) -----
// PUR-02 D4: the ending machinery is two-tier. A SUSPECT
// resolves (PursuitResolveSuspect): his own filing runs —
// the evading charge or the wanted write, against HIS
// persona — his session outcome counts (arrests count per
// suspect), his car fire closes, his blip goes. The PURSUIT
// closes (PursuitClosePursuit) only when the LAST live
// suspect resolves: the shared teardown runs, the
// pursuit-over feed line posts, the EV_PURSUIT event and
// the g_puOutcome mailbox post — once, carrying the final
// suspect's ending (D4 final-suspect rule; kPuEndGivenUp
// reaches the mailbox only from the global closers below,
// exactly as the singleton did). The DURABLE won/lost
// counts are NOT part of that final-suspect rule since
// X-7b (2026-11-14): each suspect's ending counts his own
// won/lost at his own resolve, in the per-suspect half
// below — a 3-arrests + 1-lost pursuit stores 3 won and
// 1 lost, not one verdict keyed by whoever ended last.
// A non-final resolution posts a continuation line instead
// of a pursuit-over line, and a primary resolution hands
// the primary over (D3) and re-points the seam + panel.
// PF-0 (pursuit-endings audit §8): WHY an ending fired.
// The reason is the mechanism, never the ending — three
// triggers share ending 4 (GivenUp), two mechanisms share
// ending 2 (Lost), six share ending 1 (Arrested) — so the
// reason is chosen at the resolution site, from the state
// the site already holds, and rides the resolve/close
// funnels as a parameter. 12 values: 9 per-suspect, 3
// global (a PursuitFinish close files the global reason
// on every suspect it resolves).
constexpr int32_t kPuReasonNone = 0,
                  kPuReasonCustodyGate = 1,
                  kPuReasonDetainedUpgrade = 2,
                  kPuReasonClaimBoxed = 3,
                  kPuReasonClaimBailRoll = 4,
                  kPuReasonClaimSurrender = 5,
                  kPuReasonClaimExhaustion = 6,
                  kPuReasonSuspectDead = 7,
                  kPuReasonPedGone = 8,
                  kPuReasonNoVisual = 9,
                  kPuReasonGivenUpOffDuty = 10,
                  kPuReasonGivenUpOfficerDead = 11,
                  kPuReasonGivenUpCalloutEnd = 12;
const char* PursuitEndReasonName(int32_t reason) {
    switch (reason) {
        case kPuReasonCustodyGate: return "custody-gate";
        case kPuReasonDetainedUpgrade: return "detained-upgrade";
        case kPuReasonClaimBoxed: return "claim-boxed";
        case kPuReasonClaimBailRoll: return "claim-bail-roll";
        case kPuReasonClaimSurrender: return "claim-surrender";
        case kPuReasonClaimExhaustion: return "claim-exhaustion";
        case kPuReasonSuspectDead: return "suspect-dead";
        case kPuReasonPedGone: return "ped-gone";
        case kPuReasonNoVisual: return "no-visual";
        case kPuReasonGivenUpOffDuty: return "givenup-off-duty";
        case kPuReasonGivenUpOfficerDead:
            return "givenup-officer-dead";
        case kPuReasonGivenUpCalloutEnd:
            return "givenup-callout-end";
        default: return "unknown";
    }
}
// The two PF-0 lines (audit §8.1): one per suspect
// resolution, one per pursuit close — greppable on
// reason=, through the pursuit file's own logger. The
// feed stays the player's surface; the log is the record.
void PursuitLogResolve(int32_t reason, int32_t ending) {
    StrBuf line;
    line.Add("pursuit resolve reason=");
    line.Add(PursuitEndReasonName(reason));
    line.Add(" ending ");
    line.Num(ending);
    StopLogCp(line.buf);
}
void PursuitLogEnd(int32_t origin, int32_t reason,
                   int32_t ending) {
    StrBuf line;
    line.Add("pursuit end origin=");
    line.Add(origin == kPuOriginCallout ? "callout" : "stop");
    line.Add(" reason=");
    line.Add(PursuitEndReasonName(reason));
    line.Add(" ending ");
    line.Num(ending);
    StopLogCp(line.buf);
}
// The per-suspect half of an ending: car fire close-out,
// the filing, the session counts, the durable won/lost
// count, the EMS note. No shared state moves here. The
// PF-0 reason rides in because one filing decision keys
// on it (PF-2: the ped-gone wanted skip).
void PursuitFileSuspectEnding(PursuitSuspect& s, int32_t ending,
                              int32_t reason) {
    // Car fire ends with the suspect's pursuit (section 15's
    // addition): the underneath drive-by is cleared
    // explicitly, not left to die with the state reset — a
    // surviving task would keep a freed suspect shooting
    // from his next drive.
    if (s.carFire && g_pun.driveByClear && s.ped &&
        ENTITY::DOES_ENTITY_EXIST(s.ped))
        TASK::CLEAR_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK(s.ped);
    // The car-fire observation window closes with the ending
    // (audit Finding 1): if firing was never observed, the
    // stations record says so — the selection line stands as
    // the outcome record, and no shots claim was ever posted.
    if (s.carFire && !s.carFireShotsSeen)
        StopLogCp("scenario=shoot car (shots never observed)");
    switch (ending) {
        case kPuEndArrested:
            PursuitFileEvadingFor(s);
            g_pursuitLog.arrested += 1;
            break;
        case kPuEndLost:
            // PF-2, booking tier: gone is not fled. A
            // confirmed vanish (reason=ped-gone) resolves
            // Lost for the mailbox, the feed and the session
            // count — the pursuit did lose him — but files
            // NO wanted write: the wanted flag belongs to a
            // witnessed escape (reason=no-visual), not to an
            // engine disappearance (the callout side's
            // gone/fled separation; PC frees a non-existent
            // suspect silently).
            if (reason != kPuReasonPedGone)
                PursuitWriteWantedFor(s);
            g_pursuitLog.lost += 1;
            break;
        case kPuEndGivenUp:
            // PF-1 (PUR-14): a termination is a disengage
            // (PC E-11/E-12) — it files NOTHING per suspect:
            // no wanted write, no charge, no session count,
            // and (PursuitStatsOutcomeFor) no durable won or
            // lost. The suspect is freed unresolved; the
            // close itself, the feed line, the EV_PURSUIT
            // event and the mailbox value stand unchanged.
            break;
        case kPuEndWrecked:
            g_pursuitLog.wrecked += 1;
            break;
        case kPuEndDead:
            // PF-4: a death counts in its own session
            // column (PC's killed); no charge, no wanted;
            // the durable outcome is 0 (neither — LXP12 has
            // no dead counter, so the format stays
            // byte-stable).
            g_pursuitLog.dead += 1;
            break;
        default:
            break;
    }
    // Durable stats (X-7b): THIS suspect's ending counts
    // at HIS resolve, beside the session counts above —
    // never one pursuit-level verdict at the close.
    if (g_pursuitStore) {
        const int32_t outcome = PursuitStatsOutcomeFor(ending);
        if (outcome == 1) {
            g_pursuitStore->data.won += 1;
            PursuitStatsSave();
        } else if (outcome == 2) {
            g_pursuitStore->data.lost += 1;
            PursuitStatsSave();
        }
    }
    // Better EMS: a dead suspect is a casualty scene — arm
    // the EMS suggestion at the body. PF-4 re-keyed this arm
    // from Wrecked to Dead: death was Wrecked's only producer,
    // so the arm's caseload is unchanged by the move — a
    // wreck with a live driver bails, the casualty at the
    // scene is the dead man. An arrest is Custody's; a lost /
    // given-up suspect is gone.
    if (ending == kPuEndDead && s.ped &&
        ENTITY::DOES_ENTITY_EXIST(s.ped)) {
        Vector3 sp = ENTITY::GET_ENTITY_COORDS(s.ped, true);
        Ped wreck[1] = {s.ped};
        EmsNoteCasualties(sp.x, sp.y, sp.z, wreck, 1);
    }
}
// The pursuit-level close: runs exactly once, when the last
// suspect has resolved (or a global closer finishes them
// all). ending is the FINAL suspect's ending — the one the
// mailbox, the event and the pursuit-over feed line carry
// (D4). The durable won/lost no longer rides it (X-7b):
// every suspect already counted his own at his resolve.
void PursuitClosePursuit(int32_t ending, int32_t reason) {
    PursuitState& u = g_pu;
    const int32_t origin = u.origin;
    // Batch 2 (BF5, B-23): the seam units leave with the
    // pursuit — every registry unit flagged for it (joins,
    // stop transfers, the escalation air unit) is dismissed
    // through the registry's own exit (BackupDismissUnit:
    // boarding, 5 s warp fallback, drive-off wander at
    // 18.0f, release at 130 m / 90 s; the air unit's fly-out
    // leg) instead of reverting to a normal unit at a fresh
    // park point. Units already leaving are untouched
    // (BackupDismissUnit no-ops on kBkLeaving). The seam
    // clears after the dismissals, so no unit can reach
    // the (now deleted) revert branch below.
    for (int32_t i = 0; i < kBkSlotCount; ++i) {
        BackupUnit& un = g_bk.units[i];
        if (un.used && un.pursuit) BackupDismissUnit(i, false);
    }
    // The seam clears first: no pursuit state outlives the
    // struct.
    BackupSetPursuit(false, 0, 0, false);
    PursuitStripCleanup();
    PursuitDeployCleanup();
    switch (ending) {
        case kPuEndArrested:
            Notify("Pursuit over - suspect in custody");
            break;
        case kPuEndLost:
            Notify("Suspect lost - wanted flag filed");
            break;
        case kPuEndGivenUp:
            // PF-1: the line drops the wanted claim it no
            // longer performs — a termination files nothing.
            Notify("Pursuit terminated");
            break;
        case kPuEndWrecked:
            Notify("Pursuit over - suspect vehicle wrecked");
            break;
        case kPuEndDead:
            Notify("Pursuit over - suspect dead");
            break;
        default:
            break;
    }
    if (g_pursuitStore) PursuitStatsSave();
    g_stationLogDirty = true;
    // PF-0: the close line, carrying the final suspect's
    // reason (the D4 rule — the same plumbing that carries
    // his ending) or the global reason of a PursuitFinish
    // close.
    PursuitLogEnd(origin, reason, ending);
    PushEvent(LxApi::EV_PURSUIT, origin, ending);
    g_puOutcome = ending;
    g_pu = PursuitState{};
}
// Resolve one suspect with an ending; closes the pursuit
// when he was the last one live. reason is the PF-0
// mechanism that produced this resolution, chosen by the
// caller at the site.
void PursuitResolveSuspect(int32_t idx, int32_t ending,
                           int32_t reason) {
    PursuitState& u = g_pu;
    if (idx < 0 || idx >= kPuSuspectCap) return;
    PursuitSuspect& s = u.suspects[idx];
    if (!s.live) return;
    PursuitFileSuspectEnding(s, ending, reason);
    // PF-0: every resolution logs — no exceptions.
    PursuitLogResolve(reason, ending);
    if (s.blip) StopRemoveBlip(s.blip);
    s.blip = 0;
    s.live = false;
    if (PursuitLiveCount() == 0) {
        PursuitClosePursuit(ending, reason);
        return;
    }
    // The pursuit continues on the remaining suspects: the
    // feed says so (the pursuit-over lines belong to the
    // close alone).
    switch (ending) {
        case kPuEndArrested:
            Notify("Suspect in custody - pursuit continues");
            break;
        case kPuEndLost:
            Notify("Suspect lost - pursuit continues");
            break;
        case kPuEndWrecked:
            Notify("Suspect vehicle wrecked - pursuit continues");
            break;
        case kPuEndDead:
            Notify("Suspect dead - pursuit continues");
            break;
        default:
            break;
    }
    if (idx == u.primary) {
        // D3 handover: the longest-live remaining suspect
        // takes over — the seam re-points at him and the
        // panel title names him from the next rebuild.
        u.primary = PursuitPickPrimaryIn(u.suspects,
                                         kPuSuspectCap, -1);
        PursuitSuspect& p = PursuitPrimaryRef();
        BackupSetPursuit(true, p.ped, p.veh,
                         PursuitSeamEscalated());
        PursuitBuildTitle(p);
        // Blip variety: the star moves with the role — the
        // new primary's mark takes the flashing wanted face.
        PursuitSuspectBlipFace(p, true);
    }
}
// The global-closer funnel (the singleton's PursuitFinish):
// EVERY live suspect resolves with the ending, then the
// pursuit closes with it. Callers: the officer-side endings
// (off duty / officer dead) and the PUR-14-gated callout
// end — kPuEndGivenUp's only sources, as before.
void PursuitFinish(int32_t ending, int32_t reason) {
    if (!g_pu.active) return;
    for (int32_t i = 0; i < kPuSuspectCap; ++i) {
        PursuitSuspect& s = g_pu.suspects[i];
        if (!s.live) continue;
        PursuitFileSuspectEnding(s, ending, reason);
        // PF-0: a global close files one resolve line per
        // suspect, each carrying the global reason — so a
        // GivenUp names its producer on every suspect.
        PursuitLogResolve(reason, ending);
        if (s.blip) StopRemoveBlip(s.blip);
        s.blip = 0;
        s.live = false;
    }
    PursuitClosePursuit(ending, reason);
}
// The Callouts hook: a chase-linked scene ending externally
// (officer down, off duty, dispatch cancel) closes the pursuit
// as given up. No trigger guard here (PF-1 §2.2): its
// independent surface, the Dispatch End verb, is a deliberate
// press — PC's terminate shape — and with PF-1's booking the
// teardown surfaces that collapse into it are disengages,
// not wanted-filings.
void PursuitEndFromCallout() {
    if (g_pu.active && g_pu.origin == kPuOriginCallout)
        PursuitFinish(kPuEndGivenUp, kPuReasonGivenUpCalloutEnd);
}
// --- Bail exit sequence (F5 remedy, 2026-10-30) ----------------
// The bail's leave + flee pair had the flee-foot funnel's
// defect: issued back-to-back, the flee's delivery flushed
// the leave's still-queued script-command event, so the
// exit the bail announced ("Suspect bailing on foot!") was
// never actually tasked — smart flee decided vehicle-vs-
// foot alone on a seated driver. The remedy is the stop
// side's: the leave alone at the bail, the flee under
// supervision once the exit is confirmed. The supervisor
// is a FILE-SCOPE machine, deliberately NOT PursuitState:
// PursuitFinish zeroes g_pu wholesale (g_pu =
// PursuitState{}), and this sequence must survive that
// teardown with its window intact — its state lives
// beside g_puOutcome, the file's other outliving mailbox,
// and the pursuit's cleanup neither reads nor writes it.
// It relinquishes on the suspect's death or disappearance
// (existence read every beat) and on any custody claim
// (PursuitCustodyOf — the same read the pursuit's own
// endings gate on), checked before the exit poll and the
// timeout on every beat, so no beat of the window —
// including the beat the exit confirms, the beat the
// window expires, and the first beat after a teardown —
// can issue the flee past a claim. One sequence per
// suspect slot (PUR-02): the window is 3.5 s, and a bail
// arms only when no window is open on the same ped.
// Hosted on Backup's 250 ms supervision beat (BackupTick,
// beside the car-fire observation watch): that beat
// freezes while off duty or officer-down, which is the
// safe direction — no issue can fire from a frozen beat,
// and the first resumed beat re-runs the full gate before
// anything is issued.
struct PursuitBailExitSeq {
    bool active = false;
    Ped ped = 0;
    Vehicle veh = 0;
    int32_t at = 0; // arm time (the leave's issue time)
};
// PUR-02: one machine per suspect slot — the sequence is
// per-suspect state by nature (it supervises ONE ped's
// exit), and two suspects bailing inside one window must
// not overwrite each other's supervision. The array keeps
// the file-scope placement (it still survives PursuitFinish
// wholesale), index-aligned with the suspect slots; a
// one-suspect pursuit uses slot 0 exactly as the singleton
// did.
PursuitBailExitSeq g_puBailExit[kPuSuspectCap];
// The bounded window: the existing 3,500 ms exit precedent
// — the stop side's kShootFootExitTimeoutMs budget for the
// same exit.
constexpr int32_t kPuBailExitTimeoutMs = 3500;
void PursuitBailExitArm(int32_t slot, Ped ped, Vehicle veh) {
    PursuitBailExitSeq& q = g_puBailExit[slot];
    if (q.active && q.ped == ped)
        return; // this exit is already supervised: the
                // leave is never issued twice
    q.active = true;
    q.ped = ped;
    q.veh = veh;
    q.at = MISC::GET_GAME_TIMER();
    // The leave, ALONE (its probe gates are the shipped
    // bail's own): the bail issues no further scripted task
    // to the suspect this frame — the drive-by clear above
    // it in PursuitBail is a task-clear, not a delivery —
    // so the queued leave event is the only script-command
    // event he carries into his next intelligence update,
    // and the flee is issued beats later, after the poll.
    if (g_sn.leaveVeh && veh && ENTITY::DOES_ENTITY_EXIST(veh))
        TASK::TASK_LEAVE_VEHICLE(ped, veh, 0);
}
void PursuitBailExitTickOne(PursuitBailExitSeq& q) {
    if (!q.active) return;
    const int32_t now = MISC::GET_GAME_TIMER();
    const bool alive = q.ped && ENTITY::DOES_ENTITY_EXIST(q.ped) &&
                       !ENTITY::IS_ENTITY_DEAD(q.ped, false);
    const bool custody = alive && PursuitCustodyOf(q.ped) >= 0;
    const bool out = alive && !custody && g_p2n.inAnyVeh &&
                     !PED::IS_PED_IN_ANY_VEHICLE(q.ped, false);
    const int32_t gate = FleeExitGate(alive, custody, out,
                                      now - q.at,
                                      kPuBailExitTimeoutMs);
    if (gate == kExitGateWait) return;
    q.active = false;
    if (gate == kExitGateStop) {
        if (custody)
            StopLogCp("pursuit: bail exit aborted - custody "
                      "claim");
        return; // death / disappearance stand down silently
    }
    // TIMEOUT DEGRADATION, stated plainly: when the gate
    // reads kExitGateFleeLate he is STILL SEATED at the
    // window's expiry. The flee is issued anyway — a live
    // escape beats a suspect stranded in a wrecked car
    // with no task — and smart flee's own start then
    // decides vehicle-vs-foot on the seat he is in: it may
    // choose vehicle escape (the wreck may still roll).
    // The fallback is NOT a guaranteed foot flee; the
    // stations line below records which path ran, at a
    // glance.
    if (g_sn.smartFlee) {
        Ped officer = 0;
        if (PlayerReady(officer))
            TASK::TASK_SMART_FLEE_PED(q.ped, officer, 100.0f,
                                      -1, false, false);
    }
    StopLogCp(gate == kExitGateFlee
                  ? "pursuit: bail exit confirmed - fleeing on "
                    "foot"
                  : "pursuit: bail exit timeout - vehicle "
                    "escape possible");
}
void PursuitBailExitTick() {
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        PursuitBailExitTickOne(g_puBailExit[i]);
}

// BF1 (B-12): the on-foot exits' numbers — PC's 8.5 m fight
// ring and the 25–50 s run.
constexpr float kPuFightRange = 8.5f;
constexpr int32_t kPuExhaustRunMinMs = 25000;
constexpr int32_t kPuExhaustRunMaxMs = 50000;
// BF1 (B-18): the ChaseData surrender table — the bail's
// trigger picks the roll before the mechanical bail runs.
// Wrecked (badly damaged) 50%, strip crawl (tyre burst)
// 25%, pinned (the PIT column, by the incident's phase)
// 5/25/50%.
constexpr int32_t kPuBailWrecked = 1, kPuBailStrip = 2,
                  kPuBailPinned = 3;
int32_t PursuitSurrenderRollPct(int32_t trigger, int32_t phase) {
    switch (trigger) {
        case kPuBailWrecked: return 50;
        case kPuBailStrip: return 25;
        case kPuBailPinned:
            return phase >= 3 ? 50 : phase == 2 ? 25 : 5;
        default: return 0;
    }
}
// The surrender-roll exit: on a won roll the suspect
// surrenders IN the car — engine off, speed pinned,
// indefinite hands-up — and the proximity-gated claim path
// (B-3) takes him from here. On a lost roll the caller runs
// the existing mechanical bail. True when the surrender took
// (the caller moves on); false when the roll lost (the
// caller bails). The claim + resolve ride inside, so a
// landed claim resolves here — the caller checks u.active
// after, as every other resolve site does.
bool PursuitBailRollSurrender(int32_t idx, int32_t trigger,
                              Ped officer) {
    PursuitState& u = g_pu;
    PursuitSuspect& s = u.suspects[idx];
    if (PursuitRand(0, 100) >=
        PursuitSurrenderRollPct(trigger, u.phase))
        return false;
    s.surrendered = true;
    if (s.veh && ENTITY::DOES_ENTITY_EXIST(s.veh)) {
        VEHICLE::SET_VEHICLE_ENGINE_ON(s.veh, false, true,
                                       false);
        if (g_sn.fwdSpeed)
            VEHICLE::SET_VEHICLE_FORWARD_SPEED(s.veh, 0.0f);
    }
    if (g_cun.handsUp)
        TASK::TASK_HANDS_UP(s.ped, -1, officer, -1, 0);
    Notify("Suspect surrendering in the car");
    StopLogCp("pursuit: bail surrendered in car (roll won)");
    if (PursuitClaimSuspect(s))
        PursuitResolveSuspect(idx, kPuEndArrested,
                              kPuReasonClaimBailRoll);
    return true;
}

// Bail-out (prep section 1): the car is done — disabled, pinned
// or stripped to a crawl — so the driver runs. The pursuit
// continues in foot mode; Custody's tackle/arrest flow owns the
// catch from here (the supervision watches for the claim).
void PursuitBailSuspect(int32_t idx) {
    PursuitState& u = g_pu;
    PursuitSuspect& s = u.suspects[idx];
    // A bail ends any roadblock deployment on the spot (audit
    // B-05): the deployment's props and roadblock-flagged
    // units are cleaned up here, at the bail — not left
    // standing for the whole foot pursuit until PursuitFinish.
    // Idempotent when no deployment is active (depStage 0).
    // PUR-02: the deployment is the PRIMARY's tool (D3), so
    // only the primary's bail cleans it up — a second
    // suspect going on foot leaves the block standing for
    // the chase that is still driving.
    if (idx == u.primary) PursuitDeployCleanup();
    s.bailed = true;
    s.surrendered = false;
    s.carFireIssued = false;
    // BF1 (B-12): the on-foot exits are decided at the bail —
    // the run's length (PC's 25–50 s) and whether this
    // suspect turns and fights when the officer closes on
    // foot (PC's 8.5 m ring; the 1-in-4 is this build's
    // stated choice — no PC percentage is on disk for the
    // pursuit fight).
    s.exhaustAt = PursuitNow() +
                  PursuitRand(kPuExhaustRunMinMs,
                              kPuExhaustRunMaxMs);
    s.fightOnClose = PursuitRand(0, 4) == 0;
    s.fighting = false;
    if (s.ped && ENTITY::DOES_ENTITY_EXIST(s.ped)) {
        // Car fire is a driving behaviour (section 15's
        // addition): the bail retires the underneath drive-by
        // before the leave — on foot he is the plain fleeing
        // suspect Custody's flow owns.
        if (s.carFire && g_pun.driveByClear)
            TASK::CLEAR_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK(s.ped);
        // The exit sequence arms (and issues the leave
        // alone) here; the smart flee that used to be issued
        // on this same line — the pair whose second delivery
        // flushed the first — is now the supervisor's to
        // issue on exit confirmation (PursuitBailExitTick).
        PursuitBailExitArm(idx, s.ped, s.veh);
    }
    // PF-5: the suspect's blip was created on the VEHICLE at
    // the latch, and nothing moved it at the bail — the red
    // mark stayed on the abandoned car for the entire foot
    // phase while the man ran (the panel's ON FOOT tag knew;
    // the map lied). PC's chase blip follows the ped.
    // Re-point it here: remove, re-add on the ped, re-face
    // by rank. The whole re-point is guarded on s.blip
    // (P-P4 §5.1): passengers carry no blip (s.blip == 0)
    // and must not gain one at their bail.
    if (s.blip) {
        StopRemoveBlip(s.blip);
        s.blip = 0;
        if (g_sn.blipAdd) {
            s.blip = HUD::ADD_BLIP_FOR_ENTITY(s.ped);
            if (s.blip) BlipGraveyardForget(s.blip);
            if (s.blip)
                PursuitSuspectBlipFace(s, idx == u.primary);
        }
    }
    // The seam stays live on the primary (Backup hunts
    // handles, and its on-scene units still converge on the
    // pair's position). For the singleton this re-points at
    // the bailing suspect himself — the shipped behaviour.
    PursuitSuspect& p = PursuitPrimaryRef();
    BackupSetPursuit(true, p.ped, p.veh, PursuitSeamEscalated());
    Notify("Suspect bailing on foot!");
}

// --- Spike strip tactic (prep section 2) --------------------------
// A TM spike strip placed ~30 m ahead of the suspect on its
// heading, registered in the TM placed set with the pursuit
// owner flag: TmStripTick bursts whatever crosses it — suspect,
// pursuit units and the player alike (documented TM behaviour;
// the strip does not know friend from foe). One live at a time;
// pursuit-owned, deleted at the ending.
void PursuitRequestSpike() {
    PursuitState& u = g_pu;
    // The strip is a single-target tool (D3): it is placed on
    // the PRIMARY suspect's line, and his bail closes it.
    if (!u.active || PursuitPrimaryRef().bailed) {
        Notify("No vehicle pursuit");
        return;
    }
    if (u.stripStage != 0) {
        Notify("Spike strip already deployed");
        return;
    }
    TmInit();
    u.stripStage = 1;
    u.stripDeadline = PursuitNow() + 4000;
    STREAMING::REQUEST_MODEL(kTmStripModel);
    Notify("Spike strip deploying ahead of the suspect");
    StopLogCp("pursuit: spike requested");
}
void PursuitStripTick500() {
    PursuitState& u = g_pu;
    if (u.stripStage != 1) return;
    // The deadline governs the whole deployment stage
    // (2026-11-14): before this build it bounded only the
    // model wait, so a stage-1 parked on the g_tm.loading
    // hold below waited forever and the request never
    // answered — his report was "dont know what it did".
    // Every exit from this stage now answers, in the feed
    // and in the log.
    if (PursuitNow() > u.stripDeadline) {
        u.stripStage = 0;
        Notify("Spike strip unavailable");
        StopLogCp("pursuit: spike unavailable");
        return;
    }
    if (!STREAMING::HAS_MODEL_LOADED(kTmStripModel)) {
        STREAMING::REQUEST_MODEL(kTmStripModel);
        return;
    }
    PursuitSuspect& p = PursuitPrimaryRef();
    if (!p.veh || !ENTITY::DOES_ENTITY_EXIST(p.veh)) {
        u.stripStage = 0;
        StopLogCp("pursuit: spike stood down - no suspect vehicle");
        return;
    }
    // G-03: while a TM scene load owns the placed set, the
    // strip waits at stage 1 for the next beat rather than
    // registering into a half-loaded scene; the model is
    // already in by here, so the wait costs nothing.
    if (g_tm.loading) return;
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(p.veh, true);
    const float h = ENTITY::GET_ENTITY_HEADING(p.veh);
    Vector3 at = CalloutOffset(sp, h, 30.0f, 0.0f);
    Object obj = OBJECT::CREATE_OBJECT(kTmStripModel, at, false,
                                       false, false);
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kTmStripModel);
    if (!obj) {
        u.stripStage = 0;
        Notify("Spike strip failed");
        StopLogCp("pursuit: spike failed");
        return;
    }
    // Across the suspect's line of travel.
    ENTITY::SET_ENTITY_HEADING(obj, h + 90.0f);
    if (g_tmn.placeGround) OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
    TmHardenPlaced(obj);
    int32_t cat = -1;
    for (int32_t i = 0; i < kTmCatalogCount; ++i)
        if (kTmCatalog[i].model == kTmStripModel) {
            cat = i;
            break;
        }
    // The placed-set cap guard every other creator performs
    // (PursuitDeployProp, ChkHomeEnsure; audit J-04): if the
    // registration did not take, the strip is deleted on the
    // spot and nothing is flagged — at the cap the old code
    // stranded the strip in the world AND pursuit-flagged the
    // last pre-existing prop, which pursuit cleanup would
    // then have deleted while the strip stood forever.
    if (!TmRegisterPlaced(obj, kTmStripModel, cat)) {
        Object o = obj; // the placed set is full: strand nothing
        if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
        u.stripStage = 0;
        Notify("Spike strip failed");
        StopLogCp("pursuit: spike failed");
        return;
    }
    g_tm.placed[g_tm.placedCount - 1].pursuit = true;
    u.stripObj = obj;
    u.stripStage = 2;
    // Blip variety N4 (2026-11-14): the deployed strip is
    // marked on the map — the plain dot in orange at half
    // scale — so the officer can see his own strip's placement
    // and stay off it. Retires in PursuitStripCleanup.
    ProbeStopNatives();
    if (g_sn.blipCoord) {
        u.stripBlip = HUD::ADD_BLIP_FOR_COORD(at);
        if (u.stripBlip) {
            BlipGraveyardForget(u.stripBlip);
            BlipSetSprite(u.stripBlip, 1);
            if (g_sn.blipColour)
                HUD::SET_BLIP_COLOUR(u.stripBlip, 51); // orange
            if (g_sn.blipScale)
                HUD::SET_BLIP_SCALE(u.stripBlip, 0.5f);
        }
    }
    Notify("Spike strip out");
    StopLogCp("pursuit: spike deployed");
}
const char* PursuitSpikeText() {
    if (!g_pu.active) return "No pursuit";
    switch (g_pu.stripStage) {
        case 1: return "Deploying";
        case 2: {
            // Any live suspect's crossing is the strip's hit.
            for (int32_t i = 0; i < kPuSuspectCap; ++i)
                if (g_pu.suspects[i].live &&
                    g_pu.suspects[i].stripHit)
                    return "Hit!";
            return "Out";
        }
        default: return "Deploy";
    }
}

// --- Roadblocks (prep section 2b — Automatic Roadblocks) ----------
// ONE deployment engine, two triggers: the Backup-menu Pursuit
// page's Roadblock row (manual — PursuitRequestRoadblock) and
// the automatic timed system (the deploy check in the tick
// below). Section 2b supersedes the v1 roadblock wholesale:
// no pursuit-crewed spawns, no swerve re-target — a Backup-
// pipeline unit (new capability flag: roadblock, mask 8) DRIVES
// to a spot on the suspect's route ahead and sets up; the
// composition props (cones / funnel barriers / line barriers /
// the spike strip / night work lights, all from the TM
// catalog) are placed through the TM placed set with the
// pursuit owner flag when the first unit reports on scene.
// If no capable unit can be fielded, dispatch DENIES the
// deployment (feed line) and nothing appears; if the units
// cannot get set before the suspect arrives, the deployment
// fails the same way. Outcomes are feed-line events — deployed,
// bypassed, hit, spiked, officer down — and bypass + officer
// down feed the level engine as triggers, not flavour.
//
// The block spot: the closest vehicle node to a point ~250 m
// ahead of the suspect along his heading (re-probed at ~350 m
// when the first node lands too close to be reachable). The
// deploying units spawn at the matrix distance from that
// anchor through the ordinary Backup pipeline and drive in
// Code 3 — how long that takes against the suspect's closing
// speed IS the deployment race, exactly as AR plays it.
constexpr uint32_t kPuConeModel = 0xc2339364u;     // prop_roadcone02a
constexpr uint32_t kPuBarrierModel = 0xf7752d66u;  // prop_barrier_work05
constexpr uint32_t kPuLightModel = 0x08b103b5u;    // prop_worklight_01a
int32_t PursuitTmCat(uint32_t model) {
    for (int32_t i = 0; i < kTmCatalogCount; ++i)
        if (kTmCatalog[i].model == model) return i;
    return -1;
}
// Signed distance of the suspect from the block plane, along
// the block's road axis: negative before the block, positive
// past it. (The frame's forward is (sin H, cos H) — the
// CalloutOffset convention.)
float PursuitBlockAlong(float sx, float sy) {
    const PursuitState& u = g_pu;
    const float rad = u.depH * 0.017453292f;
    return (sx - u.depX) * DoorSin(rad) +
           (sy - u.depY) * DoorCos(rad);
}
// Raise the level on an event (officer down / shots / bypass):
// +1 instantly, capped, with the dispatch line and, at level
// 5, the seam's escalation signal (the air-join rule).
void PursuitLevelEvent() {
    PursuitState& u = g_pu;
    if (u.level >= 5) return;
    u.level += 1;
    StrBuf m;
    m.Add("Dispatch: pursuit upgraded to level ");
    m.Num(u.level);
    Notify(m.buf);
    if (u.level >= 5) {
        PursuitSuspect& p = PursuitPrimaryRef();
        BackupSetPursuit(true, p.ped, p.veh,
                         PursuitSeamEscalated());
    }
}
// The level clock + the two non-block event triggers, on the
// supervision beats.
void PursuitLevelTick500(int32_t now) {
    PursuitState& u = g_pu;
    const int32_t clock = PursuitLevelAt(now - u.startedAt);
    if (clock > u.level) {
        u.level = clock;
        StrBuf m;
        m.Add("Dispatch: pursuit upgraded to level ");
        m.Num(u.level);
        Notify(m.buf);
        if (u.level >= 5) {
            PursuitSuspect& p = PursuitPrimaryRef();
            BackupSetPursuit(true, p.ped, p.veh,
                             PursuitSeamEscalated());
        }
    }
    // Shots fired by a suspect (10 s refractory: one burst of
    // fire is one event, not a level per bullet). PUR-02: any
    // live driving suspect's fire is the incident's event —
    // the refractory stays the pursuit's, shared.
    if (g_pun.shooting && now - u.shotsAt > 10000) {
        for (int32_t i = 0; i < kPuSuspectCap; ++i) {
            PursuitSuspect& s = u.suspects[i];
            if (!s.live || s.bailed || !s.ped ||
                !ENTITY::DOES_ENTITY_EXIST(s.ped))
                continue;
            if (PED::IS_PED_SHOOTING(s.ped)) {
                u.shotsAt = now;
                PursuitLevelEvent();
                break;
            }
        }
    }
    // Officer down: refresh the watch list from the live
    // registry crews + the partner, then report any watched
    // officer who has died since (once per officer).
    {
        Ped crew[21];
        int32_t cn = 0;
        for (int32_t i = 0; i < kBkSlotCount; ++i) {
            const BackupUnit& un = g_bk.units[i];
            if (!un.used) continue;
            for (int32_t ord = 0; ord < 4; ++ord) {
                const Ped o = BackupUnitOfficer(un, ord);
                if (o) crew[cn++] = o;
            }
        }
        if (g_bk.partnerPed) crew[cn++] = g_bk.partnerPed;
        const int32_t watchCap = 24;
        for (int32_t i = 0; i < cn; ++i) {
            bool known = false;
            for (int32_t w = 0; w < watchCap; ++w)
                if (u.downWatch[w] == crew[i]) {
                    known = true;
                    break;
                }
            if (!known) {
                for (int32_t w = 0; w < watchCap; ++w) {
                    if (!u.downWatch[w]) {
                        u.downWatch[w] = crew[i];
                        u.downDead[w] = false;
                        break;
                    }
                }
            }
        }
        for (int32_t w = 0; w < watchCap; ++w) {
            Ped p = u.downWatch[w];
            if (!p) continue;
            if (!ENTITY::DOES_ENTITY_EXIST(p)) {
                u.downWatch[w] = 0;
                u.downDead[w] = false;
                continue;
            }
            if (!u.downDead[w] &&
                ENTITY::IS_ENTITY_DEAD(p, false)) {
                u.downDead[w] = true;
                g_pursuitLog.officerDown += 1;
                g_stationLogDirty = true;
                Notify("Officer down!");
                PursuitLevelEvent();
            }
        }
    }
}
// Start a deployment (either trigger). manual=true is the menu
// row: exempt from the 90 s first allowance, but it stamps the
// same cadence the automatic trigger reads.
bool PursuitDeployStart(bool manual) {
    PursuitState& u = g_pu;
    if (!u.active || u.depStage != 0) return false;
    // The block is set on the PRIMARY suspect's route (D3).
    PursuitSuspect& p = PursuitPrimaryRef();
    if (p.bailed) return false;
    if (!p.veh || !ENTITY::DOES_ENTITY_EXIST(p.veh)) return false;
    ProbeBackupNatives(); // the node probe below is Backup's
    const int32_t now = PursuitNow();
    // The block spot: a vehicle node on the suspect's route
    // ahead, far enough out for a unit to drive to.
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(p.veh, true);
    const float h = ENTITY::GET_ENTITY_HEADING(p.veh);
    float bx = 0, by = 0, bz = 0, bh = h;
    bool haveSpot = false;
    if (g_bkn.nodeHead) {
        static const float kReach[2] = {250.0f, 350.0f};
        for (int32_t t = 0; t < 2 && !haveSpot; ++t) {
            Vector3 ahead = CalloutOffset(sp, h, kReach[t], 0.0f);
            Vector3 node;
            float nh = 0;
            if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                    ahead, &node, &nh, 1, 3.0f, 0.0f))
                continue;
            const float dx = node.x - sp.x, dy = node.y - sp.y;
            if (DoorSqrt(dx * dx + dy * dy) < 120.0f && t == 0)
                continue; // too close to set up: reach further
            bx = node.x;
            by = node.y;
            bz = node.z;
            bh = nh;
            haveSpot = true;
        }
    }
    if (!haveSpot) {
        if (manual)
            Notify("Dispatch: no roadblock position available");
        return false;
    }
    // Composition from the level snapshot; the spike roll is
    // part of the snapshot (AR's 0.4 at level 3+).
    const PursuitBlockComp& comp = PursuitBlockCompFor(u.level);
    u.depLevel = u.level;
    u.depSpike = comp.spikePct > 0 &&
                 PursuitRand(0, 99) < comp.spikePct;
    u.depX = bx;
    u.depY = by;
    u.depZ = bz;
    u.depH = bh;
    u.depCarsWant = comp.cars;
    u.depCarsSet = 0;
    u.depApproach = false;
    u.depHit = u.depBypass = u.depSpiked = false;
    u.depStillBeats = 0;
    // Field the cars: roadblock-capable patrol units, in
    // preference order, each parked across the road at its line
    // slot (lateral -2.1 / +2.1 in the block frame).
    static const int32_t kTypes[3] = {kBkLocalPatrol,
                                      kBkStatePatrol, kBkK9};
    int32_t fielded = 0;
    for (int32_t c = 0; c < comp.cars; ++c) {
        const float lat = c == 0 ? -2.1f : 2.1f;
        Vector3 park = CalloutOffset(MakeVec(bx, by, bz), bh,
                                     0.0f, lat);
        int32_t slot = -1;
        for (int32_t t = 0; t < 3 && slot < 0; ++t) {
            if (!BackupTypeFlag(kTypes[t], 8)) continue;
            slot = BackupRequestRoadblockUnit(
                kTypes[t], bx, by, bz, bh, park.x, park.y, park.z,
                bh + 90.0f);
        }
        if (slot < 0) break;
        u.depSlot[fielded++] = slot;
    }
    if (fielded == 0) {
        // Dispatch denies (AR's request-denied path): no capable
        // unit could be fielded, so nothing appears.
        u.depSlot[0] = u.depSlot[1] = -1;
        u.lastDeployAt = now; // the attempt consumes the cadence
        g_pursuitLog.denied += 1;
        g_stationLogDirty = true;
        Notify("Dispatch: roadblock denied - no unit available");
        return false;
    }
    // Composition short of cars (the cap bit the second one):
    // the block deploys with what answered — noted in the log.
    if (fielded < comp.cars)
        StopLogCp("pursuit: roadblock short of cars");
    // The prop models stream in parallel with the drive-in, so
    // the composition is ready the moment the first car parks.
    // Each request is flagged in depReqModels as it is made
    // (audit D-F06): PursuitDeployReleaseModels pairs exactly
    // these requests, from whichever exit releases them.
    TmInit();
    STREAMING::REQUEST_MODEL(kPuConeModel);
    u.depReqModels |= 1u;
    STREAMING::REQUEST_MODEL(kPuBarrierModel);
    u.depReqModels |= 2u;
    STREAMING::REQUEST_MODEL(kTmStripModel);
    u.depReqModels |= 4u;
    if (g_pun.clockHours) {
        const int32_t hh = CLOCK::GET_CLOCK_HOURS();
        if (hh >= 20 || hh < 6) {
            STREAMING::REQUEST_MODEL(kPuLightModel);
            u.depReqModels |= 8u;
        }
    }
    u.depStage = 1;
    u.depAt = now;
    u.lastDeployAt = now;
    g_pursuitLog.blocks += 1;
    g_stationLogDirty = true;
    Notify(manual ? "Dispatch: roadblock unit rolling"
                  : "Dispatch: automatic roadblock deploying");
    return true;
}
// The manual trigger: the Backup-menu Pursuit page's Roadblock
// row (section 2b — same engine as the automatic system).
void PursuitRequestRoadblock() {
    PursuitState& u = g_pu;
    if (!u.active || PursuitPrimaryRef().bailed) {
        Notify("No vehicle pursuit");
        return;
    }
    if (u.depStage != 0) {
        Notify(u.depStage == 1 ? "Roadblock already deploying"
                               : "Roadblock already set");
        return;
    }
    PursuitDeployStart(true);
}
// Place one composition prop through the TM placed set (the
// pursuit owner flag: scene saves skip it, the ending cleanup
// deletes it by handle) and record the handle in the
// deployment's own list.
Object PursuitDeployProp(uint32_t model, Vector3 at,
                         float heading) {
    PursuitState& u = g_pu;
    Object obj = OBJECT::CREATE_OBJECT(model, at, false, false,
                                       false);
    if (!obj) return 0;
    ENTITY::SET_ENTITY_HEADING(obj, heading);
    if (g_tmn.placeGround)
        OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj);
    TmHardenPlaced(obj);
    if (!TmRegisterPlaced(obj, model, PursuitTmCat(model))) {
        Object o = obj; // the placed set is full: strand nothing
        if (g_tmn.deleteObj) ENTITY::DELETE_OBJECT(&o);
        return 0;
    }
    g_tm.placed[g_tm.placedCount - 1].pursuit = true;
    if (u.depPropCount < 16) u.depProps[u.depPropCount++] = obj;
    return obj;
}
// Release exactly the prop models this deployment requested
// (the depReqModels flags PursuitDeployStart set), each once:
// called by PursuitDeployPlaceProps on the success path and
// by PursuitDeployCleanup on every other deployment exit —
// stage-1 failures, pursuit endings while still rolling, the
// bypass despawn, the routed-away stand-down and the bail
// (audit D-F06). The flags clear as they release, so no exit
// can release a model twice.
void PursuitDeployReleaseModels() {
    PursuitState& u = g_pu;
    if (u.depReqModels & 1u)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kPuConeModel);
    if (u.depReqModels & 2u)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kPuBarrierModel);
    if (u.depReqModels & 4u)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kTmStripModel);
    if (u.depReqModels & 8u)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kPuLightModel);
    u.depReqModels = 0;
}
// The composition goes down the moment the first deploying unit
// reports on scene (its crew is out, its car squared across
// the road): the warning cone line ahead of the cars, the
// strip in front of the car line, the funnel barriers on the
// approach shoulders (L4+), the closure barriers filling the
// span (L5), and two work lights when it is dark.
void PursuitDeployPlaceProps() {
    PursuitState& u = g_pu;
    const PursuitBlockComp& comp = PursuitBlockCompFor(u.depLevel);
    const Vector3 c = MakeVec(u.depX, u.depY, u.depZ);
    if (STREAMING::HAS_MODEL_LOADED(kPuConeModel)) {
        static const float kConeLat[6] = {-4.5f, -1.5f, 1.5f,
                                          4.5f, -3.0f, 3.0f};
        for (int32_t i = 0; i < comp.cones; ++i) {
            const float along = i < 4 ? -6.0f : -12.0f;
            PursuitDeployProp(
                kPuConeModel,
                CalloutOffset(c, u.depH, along, kConeLat[i]),
                u.depH);
        }
    }
    if (u.depSpike &&
        STREAMING::HAS_MODEL_LOADED(kTmStripModel)) {
        // Across the suspect's line of travel, the manual
        // strip's orientation; TmStripTick bursts the crossing.
        u.depStripObj = PursuitDeployProp(
            kTmStripModel, CalloutOffset(c, u.depH, -3.0f, 0.0f),
            u.depH + 90.0f);
    }
    if (u.depSpike && !u.depStripObj)
        StopLogCp("pursuit: roadblock strip did not stream in");
    if (STREAMING::HAS_MODEL_LOADED(kPuBarrierModel)) {
        for (int32_t i = 0; i < comp.funnel; ++i) {
            const float side = i == 0 ? -7.5f : 7.5f;
            PursuitDeployProp(
                kPuBarrierModel,
                CalloutOffset(c, u.depH, -25.0f, side),
                u.depH + (i == 0 ? 30.0f : -30.0f));
        }
        static const float kSpanLat[4] = {-6.5f, -4.3f, 4.3f,
                                          6.5f};
        for (int32_t i = 0; i < comp.barriers; ++i)
            PursuitDeployProp(
                kPuBarrierModel,
                CalloutOffset(c, u.depH, 0.0f, kSpanLat[i]),
                u.depH + 90.0f);
    }
    if (g_pun.clockHours) {
        const int32_t hh = CLOCK::GET_CLOCK_HOURS();
        if ((hh >= 20 || hh < 6) &&
            STREAMING::HAS_MODEL_LOADED(kPuLightModel)) {
            PursuitDeployProp(
                kPuLightModel,
                CalloutOffset(c, u.depH, -2.0f, -5.5f), u.depH);
            PursuitDeployProp(
                kPuLightModel,
                CalloutOffset(c, u.depH, -2.0f, 5.5f), u.depH);
        }
    }
    // Success path: the composition is down, so the requests
    // are paired here — and the depReqModels flags clear with
    // them, so PursuitDeployCleanup releases nothing twice
    // (audit D-F06).
    PursuitDeployReleaseModels();
}
// The deployment's failure exit (the deny's late form): the
// units could not get set — they are dismissed back through
// the registry, the cadence stays consumed, and the pursuit
// carries on without a block.
void PursuitDeployFail(const char* why) {
    PursuitDeployCleanup();
    g_pursuitLog.denied += 1;
    g_stationLogDirty = true;
    StrBuf m;
    m.Add("Dispatch: ");
    m.Add(why);
    Notify(m.buf);
}
// The outcome watches, run while a block stands (stage 2/3).
void PursuitDeployOutcomes(Vector3 sp, float speed) {
    PursuitState& u = g_pu;
    const float dx = sp.x - u.depX, dy = sp.y - u.depY;
    const float dist = DoorSqrt(dx * dx + dy * dy);
    const float along = PursuitBlockAlong(sp.x, sp.y);
    if (dist < 60.0f) u.depApproach = true;
    // Spiked: he crossed the composition's strip (TmStripTick
    // does the bursting; this watch posts the outcome and
    // starts the same degradation-to-bail clock as the manual
    // strip — burst tyres are burst tyres). G-03: the stored
    // handle is only trusted while the entity lives — a TM
    // clear can take the prop out from under the deployment
    // (PursuitTmPropsCleared normally zeroes it first; this is
    // the same check at the read site, so no path can
    // dereference a dead strip). A dead strip is a missing
    // strip: the watch simply never fires, as when the strip
    // never streamed in.
    if (u.depStripObj && !ENTITY::DOES_ENTITY_EXIST(u.depStripObj))
        u.depStripObj = 0;
    // PUR-02: the outcomes watch the PRIMARY — the block was
    // set on his route, and his strip clock is the one the
    // crossing starts.
    PursuitSuspect& p = PursuitPrimaryRef();
    if (u.depStripObj && !u.depSpiked && !p.stripHit) {
        Vector3 tp = ENTITY::GET_ENTITY_COORDS(u.depStripObj,
                                                true);
        if (PursuitDist2D(sp, tp) < 7.0f) {
            u.depSpiked = true;
            p.stripHit = true;
            p.stripHitAt = PursuitNow();
            g_pursuitLog.blockSpike += 1;
            g_stationLogDirty = true;
            Notify("Spike hit - suspect's tyres are out");
        }
    }
    if (u.depStage != 2) return;
    // Hit: he reached the block and the block stopped him —
    // the collision record (enabled at the latch) or a dead
    // stop sustained inside the block's face after a committed
    // approach.
    bool hit = false;
    if (u.depApproach && along > -14.0f && dist < 13.0f) {
        if (g_pun.collided &&
            ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING(p.veh))
            hit = true;
        if (speed < 1.5f) {
            if (++u.depStillBeats >= 2) hit = true;
        } else {
            u.depStillBeats = 0;
        }
    } else {
        u.depStillBeats = 0;
    }
    if (hit && !u.depHit) {
        u.depHit = true;
        u.depStage = 3;
        g_pursuitLog.blockHit += 1;
        g_stationLogDirty = true;
        Notify("Roadblock hit!");
        return;
    }
    // Bypassed: he crossed the block's plane still moving and
    // came out the other side — an event (the level climbs),
    // and the block then despawns as the pursuit leaves it.
    if (u.depApproach && !u.depHit && along > 18.0f &&
        speed > 5.0f) {
        u.depBypass = true;
        u.depStage = 3;
        g_pursuitLog.blockBypass += 1;
        g_stationLogDirty = true;
        Notify("Roadblock bypassed!");
        PursuitLevelEvent();
    }
}
// The deployment machine, on the supervision beats.
void PursuitDeployTick500(int32_t now) {
    PursuitState& u = g_pu;
    // The automatic trigger (AR's timing: first at 90 s, then
    // one per 60 s, never while one stands or the chase is on
    // foot — PUR-02: the PRIMARY's chase; a second suspect on
    // foot never closes the primary's block). This machine
    // also ticks with no pursuit live (depStage 0, no
    // primary): the primary pointer stays null there and
    // every read below is gated on it.
    PursuitSuspect* pp = u.active ? &PursuitPrimaryRef()
                                  : nullptr;
    if (u.depStage == 0 && pp && !pp->bailed && !pp->surrendered &&
        now - u.startedAt >= kPuFirstAutoMs &&
        (u.lastDeployAt == 0 ||
         now - u.lastDeployAt >= kPuDeployGapMs))
        PursuitDeployStart(false);
    if (u.depStage == 0) return;
    if (!pp || !pp->veh || !ENTITY::DOES_ENTITY_EXIST(pp->veh))
        return;
    Vector3 sp = ENTITY::GET_ENTITY_COORDS(pp->veh, true);
    const float speed = ENTITY::GET_ENTITY_SPEED(pp->veh);
    if (u.depStage == 1) {
        // Count the cars as their units report on scene; a slot
        // Backup freed (stood down / crew down) is forgotten.
        int32_t set = 0;
        bool rolling = false;
        for (int32_t s = 0; s < 2; ++s) {
            const int32_t slot = u.depSlot[s];
            if (slot < 0) continue;
            const BackupUnit& un = g_bk.units[slot];
            if (!un.used || !un.roadblock) {
                u.depSlot[s] = -1;
                continue;
            }
            if (un.state == kBkOnScene) ++set;
            else if (un.state == kBkLoading ||
                     un.state == kBkEnroute)
                rolling = true;
        }
        u.depCarsSet = set;
        if (set > 0) {
            // G-03: a TM scene load owns the placed set while
            // it runs — the composition waits for a later beat
            // rather than registering into a half-loaded scene.
            // The load gates ONLY the placement step below:
            // nothing else in this branch runs while it lasts.
            if (g_tm.loading) return;
            // G-03 correction (2026-10-28 review): a deferral
            // can outlast the deployment's viability — the
            // suspect may cross the block plane, or the 90 s
            // budget may run out, while the load owns the set.
            // Revalidate on the resume beat, before placing,
            // with the same two checks (same order, same
            // outcomes) the set == 0 fall-through below uses;
            // the third check there (!rolling && set == 0)
            // cannot be true in this branch by construction.
            if (PursuitBlockAlong(sp.x, sp.y) > 10.0f) {
                PursuitDeployFail(
                    "roadblock couldn't get set in time");
                return;
            }
            if (now - u.depAt > 90000) {
                PursuitDeployFail("roadblock deployment timed out");
                return;
            }
            // The first car is set: the composition goes down
            // and the block stands. Later cars join the line at
            // their park slots on their own arrival.
            PursuitDeployPlaceProps();
            u.depStage = 2;
            // Blip variety N5 (2026-11-14): the block point
            // itself is marked — the red objective (145) at the
            // block frame; the units wear their type faces.
            // Retires in PursuitDeployCleanup.
            ProbeStopNatives();
            if (g_sn.blipCoord) {
                u.depBlip = HUD::ADD_BLIP_FOR_COORD(
                    MakeVec(u.depX, u.depY, u.depZ));
                if (u.depBlip) {
                    BlipGraveyardForget(u.depBlip);
                    BlipSetSprite(u.depBlip,
                                  145); // OBJECTIVE_RED
                    if (g_sn.blipColour)
                        HUD::SET_BLIP_COLOUR(u.depBlip, 1);
                }
            }
            Notify("Roadblock deployed");
            return;
        }
        // Too late: the suspect reached the spot before any
        // unit could set up — dispatch's denial, late form.
        if (PursuitBlockAlong(sp.x, sp.y) > 10.0f) {
            PursuitDeployFail(
                "roadblock couldn't get set in time");
            return;
        }
        if (!rolling && set == 0) {
            PursuitDeployFail(
                "roadblock unit couldn't make it - denied");
            return;
        }
        if (now - u.depAt > 90000) {
            PursuitDeployFail("roadblock deployment timed out");
            return;
        }
        return;
    }
    // Stages 2/3: outcomes, then the despawn rules.
    PursuitDeployOutcomes(sp, speed);
    if (u.depStage == 3) {
        // A resolved block (bypassed, or hit and driven away
        // from) despawns as the pursuit leaves it.
        const float dx = sp.x - u.depX, dy = sp.y - u.depY;
        if (dx * dx + dy * dy > 150.0f * 150.0f) {
            PursuitDeployCleanup();
            StopLogCp("pursuit: roadblock despawned at range");
        }
        return;
    }
    // Stage 2, no outcome: he routed around the block entirely
    // (never entered its corridor) and the chase has moved on —
    // the block stands down quietly and frees its units.
    if (!u.depApproach) {
        const float dx = sp.x - u.depX, dy = sp.y - u.depY;
        if (dx * dx + dy * dy > 250.0f * 250.0f) {
            PursuitDeployCleanup();
            StopLogCp("pursuit: roadblock stood down (routed "
                      "away)");
        }
    }
}
const char* PursuitRoadblockText() {
    if (!g_pu.active) return "No pursuit";
    switch (g_pu.depStage) {
        case 1: return "Deploying";
        case 2: return "Set";
        case 3: return g_pu.depHit ? "Hit" : "Passed";
        default: return "Deploy";
    }
}
// --- PIT (prep section 2 + patch P1) -------------------------------
// Authorized by dispatch once the pursuit passes phase 1.
// Judged on contact, never counted: while authorized, contact
// between the player's vehicle and the suspect's is sampled on
// the supervision beats; at contact end the suspect's yaw swing
// and speed scrub decide "clean". A clean PIT rolls the phase's
// escalating chance for an effect — a tyre pop or an engine
// kill, alternating. Unauthorized contact is vanilla physics.
const char* PursuitPitText() {
    if (!g_pu.active) return "No pursuit";
    if (!g_pu.pitAuthorized) return "Not yet (phase 1)";
    static char buf[48];
    StrBuf b;
    b.Add("Authorized - ");
    b.Num(g_pu.pitClean);
    b.Add(" clean");
    if (g_pu.pitEffects) {
        b.Add(", ");
        b.Num(g_pu.pitEffects);
        b.Add(" fx");
    }
    CalloutStrCpy(buf, int32_t(sizeof(buf)), b.buf);
    return buf;
}
void PursuitPitTick500(Ped officer, int32_t now) {
    PursuitState& u = g_pu;
    // The sampler is single-target (D3): it judges contact
    // with the PRIMARY suspect's car.
    PursuitSuspect& p = PursuitPrimaryRef();
    if (!u.pitAuthorized || p.bailed || p.surrendered) {
        u.contact = false;
        return;
    }
    Vehicle pv = OfficerVehicle(officer);
    if (!pv || pv == p.veh || !ENTITY::DOES_ENTITY_EXIST(pv) ||
        !ENTITY::DOES_ENTITY_EXIST(p.veh)) {
        u.contact = false;
        return;
    }
    Vector3 a = ENTITY::GET_ENTITY_COORDS(pv, true);
    Vector3 b = ENTITY::GET_ENTITY_COORDS(p.veh, true);
    const float dist = PursuitDist2D(a, b);
    const bool touching = dist < 4.5f;
    if (touching && !u.contact) {
        u.contact = true;
        u.contactAt = now;
        u.contactHead = ENTITY::GET_ENTITY_HEADING(p.veh);
        u.contactSpeed = ENTITY::GET_ENTITY_SPEED(p.veh);
        return;
    }
    if (!touching && u.contact) {
        u.contact = false;
        if (now - u.lastJudgedAt < 3000) return; // cooldown
        u.lastJudgedAt = now;
        float dh = ENTITY::GET_ENTITY_HEADING(p.veh) - u.contactHead;
        while (dh > 180.0f) dh -= 360.0f;
        while (dh < -180.0f) dh += 360.0f;
        if (dh < 0) dh = -dh;
        const float nowSpeed = ENTITY::GET_ENTITY_SPEED(p.veh);
        const float scrub = u.contactSpeed > 3.0f
                                ? (u.contactSpeed - nowSpeed) /
                                      u.contactSpeed
                                : 0.0f;
        const bool clean = dh > 35.0f && scrub > 0.4f;
        if (!clean) return;
        u.pitClean += 1;
        g_pursuitLog.pits += 1;
        if (g_pursuitStore) {
            g_pursuitStore->data.pits += 1;
            PursuitStatsSave();
        }
        const int32_t chance = PursuitPitChancePct(u.phase);
        if (PursuitRand(0, 99) < chance) {
            u.pitEffects += 1;
            g_pursuitLog.pitFx += 1;
            if (u.pitEffects % 2 == 1) {
                if (g_tmn.tyreBurst) {
                    VEHICLE::SET_VEHICLE_TYRE_BURST(p.veh, 0,
                                                    true, 1000.0f);
                    // BF1 (B-21): the burst-tyre speed mult
                    // takes effect now, not at the next
                    // phase change.
                    p.tyreBurst = true;
                    PursuitDriveIssueFor(p);
                    Notify("Clean PIT - tyre out!");
                }
            } else {
                ProbeCalloutNatives();
                if (g_con.engineHealth) {
                    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(p.veh,
                                                       0.0f);
                    VEHICLE::SET_VEHICLE_ENGINE_ON(p.veh, false,
                                                   true, false);
                    Notify("Clean PIT - engine killed!");
                }
            }
        } else {
            Notify("Clean PIT!");
        }
    }
}

// --- Supervision (500 ms beats; prep section 7) ----------------------
void PursuitPanelRebuild(int32_t now) {
    PursuitState& u = g_pu;
    const int32_t elapsed = (now - u.startedAt) / 1000;
    StrBuf b;
    b.Add("TIME ");
    b.Num(elapsed / 60);
    b.Add(":");
    if (elapsed % 60 < 10) b.Add("0");
    b.Num(elapsed % 60);
    b.Add("  -  PHASE ");
    b.Num(u.phase);
    b.Add("  -  LV ");
    b.Num(u.level);
    b.Add("  -  UNITS ");
    b.Num(PursuitUnitCount());
    b.Add("  -  PIT ");
    b.Add(u.pitAuthorized ? "AUTH" : "---");
    // PUR-02: the live-suspect count rides the line when
    // more than one suspect is live (the title names the
    // primary). A one-suspect pursuit's line is byte-for-
    // byte the singleton's.
    const int32_t live = PursuitLiveCount();
    if (live > 1) {
        b.Add("  -  SUSPECTS ");
        b.Num(live);
    }
    if (PursuitPrimaryRef().bailed) b.Add("  -  ON FOOT");
    CalloutStrCpy(u.panelLine, int32_t(sizeof(u.panelLine)), b.buf);
}
// --- Car fire (section 15's shoot outcome, 2026-10-30) ------------------
// The car branch's fire, owned here in the pursuit's own
// supervision (the stop handed the gated state over at the
// latch — PursuitAdoptCarFire): a TASK_DRIVE_BY underneath
// the flee drive task. The underneath form is the native's
// own shape for exactly this — issued with the
// push-underneath flag TRUE, "the ped can be left to
// continue driving whilst shooting" (commands_task.sch:
// 1807) — so the wander the stop issued (and this
// supervision's own re-issues) keep driving while the
// drive-by rides underneath. The firing-pattern argument is
// 0: the game's own code substitutes
// FIRING_PATTERN_BURST_FIRE_DRIVEBY for a zero pattern
// (commands_task.cpp:4896), so the fire discipline is the
// game's, not an invention. Issued only while the underneath
// task reads ABSENT — the query is the supervisor's witness,
// and a live drive-by is never stacked. The target is the
// pursuing officer; the task's own abort range (50 m — the
// proven script call's figure, combat_test.sc:2739) ends
// fire the chase outruns. When the pursuit ends, the firing
// ends with it: PursuitFinish and PursuitBail clear the
// underneath task explicitly.
constexpr float kPuCarFireAbortRange = 50.0f;
constexpr int32_t kPuCarFireFrequency = 100;
void PursuitCarFireTick500(PursuitSuspect& s, Ped officer) {
    if (!s.carFire || s.bailed || s.surrendered) return;
    if (!g_pun.driveBy || !g_pun.driveByUnder) return;
    if (!s.ped || !ENTITY::DOES_ENTITY_EXIST(s.ped)) return;
    if (!g_p2n.inAnyVeh || !PED::IS_PED_IN_ANY_VEHICLE(s.ped, false))
        return;
    if (TASK::IS_DRIVEBY_TASK_UNDERNEATH_DRIVING_TASK(s.ped))
        return;
    // BF1 (B-2): a passenger has no driving task of his own,
    // so the underneath query reads absent for him even while
    // his drive-by is live — the issued latch + the shooting
    // witness stop this 500 ms beat re-issuing the same task
    // every beat. The re-issue fires only when he stopped
    // shooting and the officer is back inside the abort range.
    if (s.passenger && s.carFireIssued) {
        ProbePursuitNatives();
        if (g_pun.shooting && PED::IS_PED_SHOOTING(s.ped))
            return;
        Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
        Vector3 sp = ENTITY::GET_ENTITY_COORDS(s.ped, true);
        if (PursuitDist2D(sp, op) >= kPuCarFireAbortRange)
            return;
    }
    TASK::TASK_DRIVE_BY(s.ped, officer, 0, MakeVec(0, 0, 0),
                        kPuCarFireAbortRange, kPuCarFireFrequency,
                        true, 0);
    s.carFireIssued = true;
    // Batch 2 (BF2, B-24): issuance is confirmed by an
    // immediate poll, not by the task call's return (TASK
    // natives return void) — a drive-by already firing on
    // this first poll posts the line now and sets the seen
    // latch, so the observation watch never re-posts it;
    // the observation poll keeps watching for a burst that
    // starts later, and a drive-by that never fires is
    // never claimed.
    if (!s.carFireShotsSeen) {
        ProbePursuitNatives();
        if (g_pun.shooting && PED::IS_PED_SHOOTING(s.ped)) {
            s.carFireShotsSeen = true;
            Notify("Shots fired - driver fleeing!");
            StopLogCp("scenario=shoot car (shots observed)");
        }
    }
}
// The car branch's shots-fired confirmation (post-v0.9 audit
// Finding 1, 2026-10-30): the stop journalled the OUTCOME at
// its resolution and posted only the flee line — this watch
// posts the shots-fired line when firing is OBSERVED, and
// never before. The witness is IS_PED_SHOOTING on the
// suspect: the same native this file's level engine already
// trusts as its shots-fired witness (PursuitLevelTick500)
// and the standoff's first-shot watch reads stop-side (one
// probe, latched in this file's set as g_pun.shooting —
// dev_ng commands_ped.sch:3799, hash 0xe323e6755636a70e).
// A damage record was rejected as the witness: it proves a
// HIT, not a shot — a miss is still a shot fired, so it
// would under-report by construction. Hosted on Backup's
// 250 ms supervision beat (BackupTick, beside the auto-panic
// vitals poll) rather than this section's own 500 ms tick:
// the cost is one native call per beat per firing suspect,
// only while a car-fire pursuit is live and firing is not
// yet observed. Sampling limit, stated plainly: the
// native reads an instantaneous state, so a burst that
// starts and ends inside one 250 ms interval goes unseen —
// the drive-by's bursts run seconds at a time while the
// officer is inside the abort range, and the window is the
// pursuit's whole life, but a pursuit that ends before any
// sample lands inside a burst closes unobserved
// (PursuitFinish logs it) and the line never posts. The
// failure direction is under-claiming, never over-claiming.
void PursuitCarFireObserveTick() {
    PursuitState& u = g_pu;
    if (!u.active) return;
    ProbePursuitNatives();
    if (!g_pun.shooting) return;
    // PUR-02: the watch runs per car-fire suspect; each
    // suspect's observation window is his own.
    for (int32_t i = 0; i < kPuSuspectCap; ++i) {
        PursuitSuspect& s = u.suspects[i];
        if (!s.live || !s.carFire || s.carFireShotsSeen ||
            s.bailed || s.surrendered)
            continue;
        if (!s.ped || !ENTITY::DOES_ENTITY_EXIST(s.ped))
            continue;
        if (!PED::IS_PED_SHOOTING(s.ped)) continue;
        s.carFireShotsSeen = true;
        Notify("Shots fired - driver fleeing!");
        StopLogCp("scenario=shoot car (shots observed)");
    }
}
// PUR-02 supervision shape: the singleton's beat ran one
// suspect through ending gates, then the shared phase
// advance, then seed/visual accounting, then the vehicle
// legs. The multi-suspect beat keeps that exact order PER
// SUSPECT by running the same stages as passes over the
// slots — ending gates for every suspect, the shared phase
// advance once, seed/visual for every suspect, the panel,
// then the vehicle legs per suspect — so a one-suspect
// pursuit walks the identical sequence of checks, filings
// and feed lines it always did. A resolution that closes
// the pursuit (the last suspect) stops the beat at the
// same point the singleton's finish did.
void PursuitTick500(Ped officer, int32_t now) {
    PursuitState& u = g_pu;
    // Tactic stage machines first (their cleanups ride the
    // endings below if this beat closes the pursuit), then the
    // level engine (clock + shots + officer-down watches).
    PursuitStripTick500();
    PursuitDeployTick500(now);
    if (!u.active) return;
    PursuitLevelTick500(now);
    // Officer-side endings: off duty / down = given up —
    // every live suspect resolves, the pursuit closes once
    // (D4). PF-1 (PUR-14): both samples are single reads on
    // this beat, so each must hold on TWO consecutive beats
    // before the finish fires — a one-beat duty/death flicker
    // used to end a healthy close pursuit for every suspect
    // at once. No suspect-state guard, deliberately: PC's
    // terminate frees even a surrendered suspect (E-11); the
    // defect was the spurious firing and the escape booking,
    // never that GivenUp can fire.
    if (!g_core.onDuty) {
        if (++u.givenUpDutyBeats >= 2) {
            PursuitFinish(kPuEndGivenUp,
                          kPuReasonGivenUpOffDuty);
            return;
        }
    } else {
        u.givenUpDutyBeats = 0;
    }
    if (ENTITY::IS_ENTITY_DEAD(officer, false)) {
        if (++u.givenUpDeadBeats >= 2) {
            PursuitFinish(kPuEndGivenUp,
                          kPuReasonGivenUpOfficerDead);
            return;
        }
    } else {
        u.givenUpDeadBeats = 0;
    }
    // Pass 1 — suspect-side ending gates, per suspect.
    for (int32_t i = 0; i < kPuSuspectCap; ++i) {
        PursuitSuspect& s = u.suspects[i];
        if (!s.live) continue;
        if (!s.ped || !ENTITY::DOES_ENTITY_EXIST(s.ped)) {
            // PF-2, grace tier: the resolve used to fire on
            // FIRST observation of handle invalidity — no
            // grace of any kind. Stamp the first observation
            // and resolve only when a later beat (one full
            // beat on, >= 500 ms) still finds him gone: a
            // transient handle invalidity (one beat of
            // streaming churn) can no longer end a pursuit
            // or file a record. The custody/death/bailed
            // gates below are skipped for the stamp beat by
            // construction, and Pass 1 runs first on the
            // confirming beat too, so no false Arrested or
            // Dead can slip in ahead of the delayed resolve.
            if (!s.goneSince) s.goneSince = now;
            else if (now - s.goneSince >= 500) {
                PursuitResolveSuspect(i, kPuEndLost,
                                      kPuReasonPedGone);
                if (!u.active) return;
            }
            continue;
        }
        s.goneSince = 0; // he exists — the stamp clears
        const int32_t custodyIdx = PursuitCustodyOf(s.ped);
        if (custodyIdx >= 0 &&
            g_custody[custodyIdx].base == kCustArrested) {
            PursuitResolveSuspect(i, kPuEndArrested,
                                  kPuReasonCustodyGate);
            if (!u.active) return;
            continue;
        }
        if (custodyIdx >= 0) {
            // G-13: the suspect is in custody but merely
            // DETAINED (e.g. detained through a traffic stop
            // or the custody verbs while the pursuit stood
            // open) — that is not an arrest, and this gate
            // used to conclude the pursuit as one anyway.
            // Upgrade the entry through CustodyArrest's own
            // path and conclude only once the entry itself is
            // arrested; a blocked entry (transport
            // bookkeeping) leaves the suspect unresolved and
            // the next beat re-evaluates.
            if (CustodyUpgradeArrest(s.ped, officer) ==
                kCustArrestUpgraded) {
                PursuitResolveSuspect(i, kPuEndArrested,
                                      kPuReasonDetainedUpgrade);
                if (!u.active) return;
                continue;
            }
        }
        if (ENTITY::IS_ENTITY_DEAD(s.ped, false)) {
            // PF-4: death resolves as its own ending, not
            // as a wreck.
            PursuitResolveSuspect(i, kPuEndDead,
                                  kPuReasonSuspectDead);
            if (!u.active) return;
            continue;
        }
        // BF1 (B-12): the bailed suspect's on-foot exits.
        // Pass 3 skips bailed suspects, so the foot
        // surrender's claim retry lives here, beside the
        // gates that already run for him.
        if (s.bailed) {
            if (s.surrendered) {
                if (PursuitClaimSuspect(s)) {
                    PursuitResolveSuspect(
                        i, kPuEndArrested,
                        kPuReasonClaimExhaustion);
                    if (!u.active) return;
                }
                continue;
            }
            if (!s.fighting && s.fightOnClose &&
                g_p2n.inAnyVeh &&
                !PED::IS_PED_IN_ANY_VEHICLE(officer, false)) {
                // The fight branch: the officer closed on
                // foot inside PC's 8.5 m ring and the bail's
                // roll said this suspect turns — one helper
                // call, the callout's own combat.
                Vector3 op = ENTITY::GET_ENTITY_COORDS(officer,
                                                       true);
                Vector3 sp = ENTITY::GET_ENTITY_COORDS(s.ped,
                                                       true);
                if (PursuitDist2D(sp, op) < kPuFightRange) {
                    s.fighting = true;
                    s.exhaustAt = 0;
                    CalloutCombatPed(s.ped, officer);
                    StopLogCp("pursuit: suspect turned and "
                              "fought");
                    continue;
                }
            }
            // The exhaustion exit: the run is over, he stops
            // and surrenders — the boxed claim path (B-3)
            // takes him from here.
            if (s.exhaustAt && now >= s.exhaustAt) {
                s.exhaustAt = 0;
                s.surrendered = true;
                if (g_cun.handsUp)
                    TASK::TASK_HANDS_UP(s.ped, -1, officer, -1,
                                        0);
                Notify("Suspect exhausted - surrendering");
                StopLogCp("pursuit: suspect exhausted - "
                          "surrendering");
                if (PursuitClaimSuspect(s)) {
                    PursuitResolveSuspect(
                        i, kPuEndArrested,
                        kPuReasonClaimExhaustion);
                    if (!u.active) return;
                }
                continue;
            }
        }
    }
    // Phase advance (time-driven; the seam's escalation flag
    // rides phase 3 — the Backup heli rule reads it there).
    // Shared, from the pursuit's own start: a join does not
    // restart the incident clock.
    const int32_t ph = PursuitPhaseAt(now - u.startedAt);
    if (ph != u.phase) {
        u.phase = ph;
        PursuitDriveIssue();
        PursuitSuspect& p = PursuitPrimaryRef();
        BackupSetPursuit(true, p.ped, p.veh,
                         PursuitSeamEscalated());
        Notify(ph == 2 ? "Pursuit escalating - reckless driving"
                       : "Pursuit desperate - suspect taking risks");
    }
    if (!u.pitAuthorized && u.phase >= 2) {
        u.pitAuthorized = true;
        Notify("Dispatch: PIT authorized");
    }
    // Pass 2 — seed re-resolve + visual accounting, per
    // suspect. Lost is per-suspect (D4): one suspect out of
    // sight for 30 s files his own Lost while the pursuit
    // stands on the others.
    Vector3 op = ENTITY::GET_ENTITY_COORDS(officer, true);
    for (int32_t i = 0; i < kPuSuspectCap; ++i) {
        PursuitSuspect& s = u.suspects[i];
        if (!s.live) continue;
        // Persona seed can lag the latch by a beat (the stop's
        // slot is captured, but a callout suspect ensures his
        // at start; re-resolve once if the record lands late).
        if (!s.seed && s.personaSlot >= 0 && s.personaSlot < 16) {
            const PersonaRec& ps = g_core.personas[s.personaSlot];
            // G-06/07 Gate C (2026-10-28 gameplay audit): same
            // validation as the start copy — a rejected slot
            // copies nothing and s.seed stays 0, so the durable
            // consumers of the copy (charge filing, the wanted
            // record write) keep skipping: no stale copy of a
            // wrong seed can form here.
            if (ps.used && ps.ped == s.ped) s.seed = ps.seed;
        }
        // PF-3: a surrendered suspect is not fleeing — he
        // is in the surrender task, not the evade task
        // (PC's escape ladder filters on the evade task).
        // Pass 2 used to visual-account him anyway, so a
        // boxed, engine-off, hands-up man whose claim never
        // landed resolved Lost + wanted after 30 s at range:
        // the visible state and the booking contradicted
        // each other. Refresh his visual stamp and skip the
        // Lost test — refresh, not bare skip, so if the
        // surrender later cancels (the Pass-3 break-and-
        // drive) his escape clock restarts from the
        // cancellation, never from a stale pre-surrender
        // stamp.
        if (s.surrendered) {
            s.lastVisualAt = now;
            continue;
        }
        // Visual contact: the officer within 150 m — or the
        // air unit on station over the suspect (prep section
        // 2: the heli's eyes pause the loss timer).
        const Entity anchor = s.bailed ? Entity(s.ped)
                                       : Entity(s.veh);
        Vector3 sp = ENTITY::GET_ENTITY_COORDS(anchor, true);
        bool visual = PursuitDist2D(sp, op) < 150.0f;
        if (!visual) {
            const BackupUnit& air = g_bk.units[kBkAirSlot];
            if (air.used && air.veh &&
                ENTITY::DOES_ENTITY_EXIST(air.veh)) {
                Vector3 ap = ENTITY::GET_ENTITY_COORDS(air.veh,
                                                       true);
                if (PursuitDist2D(sp, ap) < 250.0f) visual = true;
            }
        }
        if (visual) s.lastVisualAt = now;
        if (now - s.lastVisualAt > 30000) {
            PursuitResolveSuspect(i, kPuEndLost,
                                  kPuReasonNoVisual);
            if (!u.active) return;
            continue;
        }
    }
    PursuitPanelRebuild(now);
    // Pass 3 — the vehicle legs, per suspect. A bailed
    // suspect is foot mode: his endings were the passes
    // above, exactly as the singleton's early return had it.
    // A goneSince-stamped suspect (PF-2) is mid-confirmation:
    // his legs wait too, so the vehicle-gone leg below cannot
    // bail a man who no longer exists and post "Suspect
    // bailing on foot!" for him (P-P4 §2.4 build note).
    for (int32_t i = 0; i < kPuSuspectCap; ++i) {
        PursuitSuspect& s = u.suspects[i];
        if (!s.live || s.bailed || s.goneSince) continue;
        if (!s.veh || !ENTITY::DOES_ENTITY_EXIST(s.veh)) {
            PursuitBailSuspect(i); // the car went away: he runs
            continue;
        }
        Vector3 sp = ENTITY::GET_ENTITY_COORDS(s.veh, true);
        const float speed = ENTITY::GET_ENTITY_SPEED(s.veh);
        // Strip crossing (the TM tick bursts the tyres; this
        // watch starts the degradation-to-bail clock).
        if (u.stripStage == 2 && !s.stripHit && u.stripObj) {
            Vector3 tp = ENTITY::GET_ENTITY_COORDS(u.stripObj,
                                                    true);
            if (PursuitDist2D(sp, tp) < 7.0f) {
                s.stripHit = true;
                s.stripHitAt = now;
                Notify("Suspect is on the spike strip!");
            }
        }
        // The burst confirmation (2026-11-14): the proximity
        // watch above says he REACHED the strip; this read
        // says it WORKED — the first road wheel the tyre
        // state reports burst (the TM strip layer's own
        // already-burst read, IS_VEHICLE_TYRE_BURST) posts
        // the confirmation once per suspect, feed and log.
        // Without it a crossing whose burst the TM footprint
        // (±1.2 m across the strip's centreline) never
        // engaged looked exactly like a hit, and a hit
        // looked exactly like nothing — his report.
        if (s.stripHit && !s.stripBurst && g_pun.tyreCheck) {
            static constexpr int32_t kStripWheels[4] = {0, 1, 4,
                                                        5};
            for (int32_t w : kStripWheels) {
                if (VEHICLE::IS_VEHICLE_TYRE_BURST(s.veh, w,
                                                   true)) {
                    s.stripBurst = true;
                    Notify("Spike hit - suspect's tyres are out");
                    StopLogCp("pursuit: spike hit");
                    // BF1 (B-21): the burst-tyre speed mult
                    // takes effect now.
                    PursuitDriveIssueFor(s);
                    break;
                }
            }
        }
        // Disabled -> bail (prep section 1).
        bool wrecked = false;
        if (g_pun.driveable &&
            !VEHICLE::IS_VEHICLE_DRIVEABLE(s.veh, false))
            wrecked = true;
        if (g_pun.engineHealthGet &&
            VEHICLE::GET_VEHICLE_ENGINE_HEALTH(s.veh) <= 0.0f)
            wrecked = true;
        // PF-3 sibling (the P-P4 §8 kill): the wreck leg is
        // guarded on s.surrendered. Unguarded, a wreck-
        // triggered in-car surrender whose claim was out of
        // range — the normal case — was RE-ROLLED at 50%
        // every beat (the car stays undriveable, so the
        // condition persists), and a lost re-roll bailed
        // him, clearing the surrender: the surrender was
        // revoked by dice within a beat or two, and won
        // re-rolls spammed the feed/log lines. The surrender
        // hold below owns a surrendered suspect; a wrecked
        // surrendered car falls through to it.
        if (wrecked && !s.surrendered) {
            // BF1 (B-18): the surrender roll before the bail.
            if (!PursuitBailRollSurrender(i, kPuBailWrecked,
                                          officer))
                PursuitBailSuspect(i);
            if (!u.active) return;
            continue;
        }
        if (speed < 0.5f) {
            if (!s.stillSince) s.stillSince = now;
        } else {
            s.stillSince = 0;
        }
        const int32_t stillMs = s.stillSince ? now - s.stillSince
                                             : 0;
        // Post-strip crawl -> bail soon after (prep section 2).
        // PF-3 sibling: guarded on s.surrendered for the same
        // reason as the wreck leg — the crawl clock keeps
        // accumulating after the surrender it produced, and
        // an unguarded leg re-rolled (25%) and could revoke
        // that surrender by dice.
        if (s.stripHit && speed < 4.0f && !s.surrendered) {
            if (!s.slowSince) s.slowSince = now;
            else if (now - s.slowSince > 5000) {
                // BF1 (B-18): the surrender roll before the
                // bail.
                if (!PursuitBailRollSurrender(i, kPuBailStrip,
                                              officer))
                    PursuitBailSuspect(i);
                if (!u.active) return;
                continue;
            }
        } else {
            s.slowSince = 0;
        }
        // Boxed geometry (prep section 1): officer vehicles
        // within 12 m of the suspect car — the player's +
        // seam units'.
        int32_t nearOfficerVehs = 0;
        {
            Vehicle pv = OfficerVehicle(officer);
            if (pv && pv != s.veh &&
                ENTITY::DOES_ENTITY_EXIST(pv)) {
                Vector3 pp = ENTITY::GET_ENTITY_COORDS(pv, true);
                if (PursuitDist2D(sp, pp) < 12.0f)
                    ++nearOfficerVehs;
            }
            for (int32_t j = 0; j < kBkSlotCount; ++j) {
                const BackupUnit& un = g_bk.units[j];
                if (!un.used || !un.pursuit || !un.veh ||
                    un.veh == s.veh)
                    continue;
                if (!ENTITY::DOES_ENTITY_EXIST(un.veh)) continue;
                Vector3 up = ENTITY::GET_ENTITY_COORDS(un.veh,
                                                        true);
                if (PursuitDist2D(sp, up) < 12.0f)
                    ++nearOfficerVehs;
            }
        }
        const bool boxed = nearOfficerVehs >= 2;
        if (boxed && speed < 0.5f) {
            if (!s.boxedSince) s.boxedSince = now;
        } else {
            // Any movement (>= 0.5 m/s), boxed or not, breaks
            // the accumulation: surrender needs CONTINUOUS
            // stillness (audit F-D02; stillSince above resets
            // the same way).
            s.boxedSince = 0;
        }
        if (s.surrendered) {
            // Hold the surrender: speed pinned, claim retried
            // each beat; if he breaks and drives, the chase
            // resumes. (The singleton returned here; per
            // suspect the beat moves on to the next suspect —
            // his own car fire / PIT stay skipped this beat,
            // as the return had them.)
            if (g_sn.fwdSpeed)
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(s.veh, 0.0f);
            if (PursuitClaimSuspect(s)) {
                PursuitResolveSuspect(i, kPuEndArrested,
                                      kPuReasonClaimSurrender);
                if (!u.active) return;
            } else if (speed > 3.0f) {
                s.surrendered = false;
                s.boxedSince = 0;
                PursuitDriveIssueFor(s);
            }
            continue;
        }
        if (s.boxedSince && boxed && speed < 0.5f &&
            now - s.boxedSince >= 4000) {
            s.surrendered = true;
            VEHICLE::SET_VEHICLE_ENGINE_ON(s.veh, false, true,
                                           false);
            if (g_sn.fwdSpeed)
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(s.veh, 0.0f);
            // BF1 (B-3): INDEFINITE — the standoff's own shape
            // — until the proximity-gated claim lands.
            if (g_cun.handsUp)
                TASK::TASK_HANDS_UP(s.ped, -1, officer, -1, 0);
            Notify("Suspect is boxed in - surrendering");
            if (PursuitClaimSuspect(s)) {
                PursuitResolveSuspect(i, kPuEndArrested,
                                      kPuReasonClaimBoxed);
                if (!u.active) return;
            }
            continue;
        }
        // Pinned (prep section 1): stationary 8 s with the
        // officer right there and no box — stuck on geometry;
        // he runs.
        if (stillMs >= 8000 && !boxed &&
            PursuitDist2D(sp, op) < 25.0f) {
            // BF1 (B-18): the surrender roll before the bail.
            if (!PursuitBailRollSurrender(i, kPuBailPinned,
                                          officer))
                PursuitBailSuspect(i);
            if (!u.active) return;
            continue;
        }
        PursuitCarFireTick500(s, officer);
        // The PIT sampler is single-target (D3): it runs at
        // the end of the PRIMARY's leg, where the singleton
        // ran it.
        if (i == u.primary) PursuitPitTick500(officer, now);
    }
}

// --- Panel (the only per-frame work; prep sections 5+7) --------------
void PursuitDrawPanel() {
    if (!g_pu.active || g_menu.open) return;
    if (!g_pu.panelTitle[0]) return;
    // The pursuit's dispatch box (2026-10-21 unification, his
    // "same mod for pursuit"): the pursuit's live box is a
    // dispatch box — the shared DrawDispatchBox construction
    // (the callout box's family: same anchor, row
    // metrics), standing for the whole pursuit from latch to
    // every ending. Its CONTENT is the pursuit panel's,
    // unchanged: the title row (PURSUIT - model + plate) and
    // the status line (TIME / PHASE / LV / UNITS / PIT),
    // prebuilt by PursuitPanelRebuild. Small + low form
    // (2026-10-20, his photo order): w 0.300 (its status line
    // needs the width — the maximal composition, 31.79 em,
    // fits through MenuFitScale at 0.263 against the 0.284
    // inner budget; the title's worst renders 0.162), rows
    // 0.27. Placement (2026-10-21 11:25): the family's band —
    // bottom of the screen, right of the minimap, on the
    // kDispatchBoxBottom anchor (the clearance math lives
    // at DrawDispatchBox; this box's right edge reaches
    // 0.518, across the radar readout's worst-case span,
    // but ToolsSuspended carries PursuitActive, so the
    // readout never shares a frame with it). Stacking: a
    // callout-born pursuit leaves its callout ACTIVE
    // (stage 20) for the pursuit's whole life, so this box
    // used to stack directly above the callout's box (its
    // 0.081 height + a 0.006 gap) and drop to the solo
    // anchor when the callout ended mid-pursuit. The
    // merged display (2026-11-15, his order: "instead of
    // having callout and pursuit, when they show at the
    // same time just mix them together as one") retires
    // the stack: while both surfaces are live this panel
    // draws NOTHING — its two rows ride inside the live
    // callout box as one merged block (CalloutsTick's
    // draw, CalloutPursuitMerged) — and this function only
    // ever draws the solo (stop-born) panel, always at the
    // anchor itself. The old stacking offset is gone with
    // the stack: past the stand-down below, a live callout
    // box beside this panel is impossible by construction.
    // Draw count: 18 calls/frame after the unification;
    // 16 since the text-only change below (the rect's 2
    // calls are gone). The merged block costs 40 — the
    // same total the stacked pair cost (24 + 16).
    if (CalloutPursuitMerged()) return;
    const float bottom = kDispatchBoxBottom;
    const char* texts[2] = {g_pu.panelTitle, g_pu.panelLine};
    static const int32_t rgb[2][3] = {{255, 255, 255},
                                      {235, 240, 245}};
    // Rect off (2026-11-15, his order in the Drawing audit
    // chat: "pursuit panel should be fixed as callouts
    // is"): the pursuit panel now draws TEXT ONLY, exactly
    // as the callout live box does since 185ce45f — same
    // texts, same position, same lifetime; only the
    // background rect is gone (18 -> 16 calls/frame).
    DrawDispatchBox(bottom, 0.300f, 2, texts, rgb, false);
}
void PursuitTick() {
    PursuitStatsAdopt();
    if (!g_pu.active) return;
    Ped officer = 0;
    if (!PlayerReady(officer)) return;
    const int32_t now = PursuitNow();
    if (now - g_pu.lastBeat >= 500) {
        g_pu.lastBeat = now;
        PursuitTick500(officer, now);
        if (!g_pu.active) return;
    }
    PursuitDrawPanel();
}

// --- Self-tests (PHASE11; native-free) --------------------------------
// (1) Latch wiring: both entry points fail closed on null
// handles, the boot invariants hold (no live pursuit, empty
// outcome mailbox, seam inactive after Backup's own dry run).
bool PursuitLatchSelfTest() {
    bool ok = true;
    if (PursuitStartFromStop(0, 0, -1)) ok = false;
    if (PursuitStartFromCallout(0, 0)) ok = false;
    if (PursuitActive()) ok = false;
    if (PursuitOutcome() != 0) ok = false;
    if (BackupPursuitActive()) ok = false;
    // The evading charges resolve by name in the penal pack.
    if (PursuitFindCharge("Fleeing Traffic Stop") < 0) ok = false;
    if (PursuitFindCharge("Evading Arrest") < 0) ok = false;
    // X-7: the name a suspect files is chosen from HIS OWN
    // latch origin — the stop latch earns the fleeing-stop
    // charge; the callout latch (and any unknown origin)
    // earns the generic evading charge. Pinned as charge
    // indices so the mapping itself is what is tested.
    if (PursuitFindCharge(PursuitEvadingChargeName(
            kPuOriginStop)) !=
        PursuitFindCharge("Fleeing Traffic Stop"))
        ok = false;
    if (PursuitFindCharge(PursuitEvadingChargeName(
            kPuOriginCallout)) !=
        PursuitFindCharge("Evading Arrest"))
        ok = false;
    if (PursuitFindCharge(PursuitEvadingChargeName(0)) !=
        PursuitFindCharge("Evading Arrest"))
        ok = false;
    return ok;
}
// (2) The phase clock + PIT chance ladder + the stats store's
// pack/unpack roundtrip + the BF1 capability model, surrender
// table and proximity/fight numbers.
bool PursuitPhaseSelfTest() {
    bool ok = true;
    if (PursuitPhaseAt(0) != 1) ok = false;
    if (PursuitPhaseAt(29999) != 1) ok = false;
    if (PursuitPhaseAt(30000) != 2) ok = false;
    if (PursuitPhaseAt(89999) != 2) ok = false;
    if (PursuitPhaseAt(90000) != 3) ok = false;
    // BF1 (B-21): the per-suspect capability model replaces
    // the phase ladder's speeds — the cap is rolled 20–50
    // (ChaseData) at the latch, the style cut is the shipped
    // phase-2 speed (33), the burst-tyre mult is 0.15.
    if (kPuCapSpeedMin != 20.0f || kPuCapSpeedMax != 50.0f ||
        !(kPuCapSpeedMin < kPuCapSpeedMax))
        ok = false;
    if (PursuitCapStyleFor(20.0f) != 786469) ok = false;
    if (PursuitCapStyleFor(32.9f) != 786469) ok = false;
    if (PursuitCapStyleFor(33.0f) != 786468) ok = false;
    if (PursuitCapStyleFor(50.0f) != 786468) ok = false;
    if (PursuitDriveSpeedFor(40.0f, false) != 40.0f) ok = false;
    if (kPuBurstTyreMult != 0.15f) ok = false;
    const float burstSpeed = PursuitDriveSpeedFor(40.0f, true);
    if (!(burstSpeed > 5.9f && burstSpeed < 6.1f)) ok = false;
    PursuitSuspect dflt;
    if (dflt.capSpeed != 26.0f || dflt.capStyle != 786469 ||
        dflt.tyreBurst || dflt.passenger || dflt.carFireIssued ||
        dflt.exhaustAt != 0 || dflt.fightOnClose || dflt.fighting)
        ok = false;
    // BF1 (B-18): the surrender-roll table.
    if (PursuitSurrenderRollPct(kPuBailWrecked, 1) != 50)
        ok = false;
    if (PursuitSurrenderRollPct(kPuBailStrip, 1) != 25)
        ok = false;
    if (PursuitSurrenderRollPct(kPuBailPinned, 1) != 5)
        ok = false;
    if (PursuitSurrenderRollPct(kPuBailPinned, 2) != 25)
        ok = false;
    if (PursuitSurrenderRollPct(kPuBailPinned, 3) != 50)
        ok = false;
    if (PursuitSurrenderRollPct(0, 1) != 0) ok = false;
    // BF1 (B-3/B-12/B-2): the claim range is the custody verb
    // range; the fight ring is PC's 8.5 m; the exhaustion run
    // is PC's 25–50 s; the passenger armed roll is 1-in-4.
    if (kPuClaimRange != 3.0f) ok = false;
    if (kPuFightRange != 8.5f) ok = false;
    if (kPuExhaustRunMinMs != 25000 ||
        kPuExhaustRunMaxMs != 50000)
        ok = false;
    if (!PursuitPassengerArmed(0)) ok = false;
    if (PursuitPassengerArmed(1) || PursuitPassengerArmed(2) ||
        PursuitPassengerArmed(3))
        ok = false;
    if (PursuitPitChancePct(1) != 0) ok = false;
    if (PursuitPitChancePct(2) != 25 || PursuitPitChancePct(3) != 40)
        ok = false;
    PursuitStatsData d;
    d.pursuits = 7;
    d.won = 3;
    d.lost = 4;
    d.pits = 5;
    uint32_t w[4];
    int32_t n = 0;
    PursuitStatsPack(d, w, n);
    if (n != 4) ok = false;
    PursuitStatsData back;
    if (!PursuitStatsUnpack(w, n, back)) ok = false;
    else if (back.pursuits != 7 || back.won != 3 ||
             back.lost != 4 || back.pits != 5)
        ok = false;
    if (PursuitStatsUnpack(w, 3, back)) ok = false;
    // X-7b: each ending's durable outcome — arrested counts
    // a win, lost a loss, wrecked neither. PF-1 moved
    // given-up to neither (a termination files nothing).
    if (PursuitStatsOutcomeFor(kPuEndArrested) != 1) ok = false;
    if (PursuitStatsOutcomeFor(kPuEndLost) != 2) ok = false;
    if (PursuitStatsOutcomeFor(kPuEndGivenUp) != 0) ok = false;
    if (PursuitStatsOutcomeFor(kPuEndWrecked) != 0) ok = false;
    // PF-4: death's durable outcome is neither (0).
    if (PursuitStatsOutcomeFor(kPuEndDead) != 0) ok = false;
    if (PursuitStatsOutcomeFor(0) != 0) ok = false;
    // PF-0: the reason table — all 12 mechanisms named, the
    // three GivenUp producers distinct, none falling through
    // to "unknown".
    {
        const char* names[13];
        for (int32_t r = 0; r <= 12; ++r)
            names[r] = PursuitEndReasonName(r);
        if (!names[1] || names[1][0] == 'u') ok = false;
        for (int32_t r = 1; r <= 12; ++r) {
            if (!names[r] || !names[r][0]) ok = false;
            for (int32_t q = r + 1; q <= 12; ++q) {
                const char* a = names[r];
                const char* b = names[q];
                bool same = true;
                for (int32_t k = 0;; ++k) {
                    if (a[k] != b[k]) { same = false; break; }
                    if (!a[k]) break;
                }
                if (same) ok = false;
            }
        }
    }
    // DECISION 5: PC's tactic selection truth table
    // (EnhancedPursuitAI.cs:80-95) — either side on foot is
    // Fullout; both seated: ahead + under 40 m is Slightly,
    // over 130 m is Fullout, everything else Safe — plus
    // the per-tactic aggressiveness (:160-183).
    if (PursuitTacticSelect(false, false, 10.0f) != kTacticFullout)
        ok = false;
    if (PursuitTacticSelect(false, true, 200.0f) != kTacticFullout)
        ok = false;
    if (PursuitTacticSelect(true, true, 39.5f) != kTacticSlightly)
        ok = false;
    if (PursuitTacticSelect(true, true, 40.0f) != kTacticSafe)
        ok = false;
    if (PursuitTacticSelect(true, false, 40.0f) != kTacticSafe)
        ok = false;
    if (PursuitTacticSelect(true, true, 100.0f) != kTacticSafe)
        ok = false;
    if (PursuitTacticSelect(true, false, 130.0f) != kTacticSafe)
        ok = false;
    if (PursuitTacticSelect(true, false, 130.5f) != kTacticFullout)
        ok = false;
    if (PursuitTacticSelect(true, true, 131.0f) != kTacticFullout)
        ok = false;
    if (PursuitTacticAggressiveness(kTacticSafe) != 0.1f) ok = false;
    if (PursuitTacticAggressiveness(kTacticSlightly) != 0.5f)
        ok = false;
    if (PursuitTacticAggressiveness(kTacticFullout) != 1.0f)
        ok = false;
    return ok;
}
// (3) Tier 2 descriptor counts + builder shapes (the unlock:
// every T2 skin rides an existing archetype variant range).
bool PursuitT2SelfTest() {
    int32_t t2 = 0, stolenFam = 0;
    bool ok = true;
    for (int32_t i = 0; i < kCalloutDescCount; ++i) {
        const CalloutDesc& d = kCalloutDescs[i];
        if (d.tier != 3) continue;
        ++t2;
        const bool shape =
            (d.arch == kCoArchA6 && d.variant >= 9 &&
             d.variant <= 17) ||
            (d.arch == kCoArchA4 && d.variant >= 9 &&
             d.variant <= 11) ||
            (d.arch == kCoArchA2 && d.variant == 7);
        if (!shape) ok = false;
        if (CalloutNameHas(d.name, "Stolen") ||
            CalloutNameHas(d.name, "Money Truck"))
            ++stolenFam;
    }
    if (t2 != 14) ok = false;
    if (stolenFam != 8) ok = false;
    g_testReport.puT2 = t2;
    return ok;
}
// (4) The level ladder (section 2b): the 90 s clock steps and
// cap, the automatic-timing constants, and the composition
// table's cumulative shape — cars 1 -> 2 at L2, spikes only
// from L3 at AR's 0.4, funnel only from L4, the only line
// barriers at L5, and no column ever shrinking as it climbs.
bool PursuitLevelSelfTest() {
    bool ok = true;
    if (PursuitLevelAt(0) != 1) ok = false;
    if (PursuitLevelAt(89999) != 1) ok = false;
    if (PursuitLevelAt(90000) != 2) ok = false;
    if (PursuitLevelAt(180000) != 3) ok = false;
    if (PursuitLevelAt(270000) != 4) ok = false;
    if (PursuitLevelAt(360000) != 5) ok = false;
    if (PursuitLevelAt(3600000) != 5) ok = false;
    if (kPuFirstAutoMs != 90000 || kPuDeployGapMs != 60000)
        ok = false;
    const PursuitBlockComp& c1 = PursuitBlockCompFor(1);
    if (c1.cars != 1 || c1.cones <= 0 || c1.spikePct != 0 ||
        c1.funnel != 0 || c1.barriers != 0)
        ok = false;
    for (int32_t l = 2; l <= 5; ++l) {
        const PursuitBlockComp& a = PursuitBlockCompFor(l - 1);
        const PursuitBlockComp& b = PursuitBlockCompFor(l);
        if (b.cars < a.cars || b.cones < a.cones ||
            b.funnel < a.funnel || b.barriers < a.barriers)
            ok = false; // cumulative: never shrinks
        if (b.cars != 2) ok = false;
    }
    if (PursuitBlockCompFor(2).spikePct != 0) ok = false;
    if (PursuitBlockCompFor(3).spikePct != 40) ok = false;
    if (PursuitBlockCompFor(4).funnel <= 0) ok = false;
    if (PursuitBlockCompFor(5).barriers <= 0) ok = false;
    if (PursuitBlockCompFor(0).cars != 1) ok = false; // clamps
    if (PursuitBlockCompFor(9).cars != 2) ok = false;
    return ok;
}
// (5) The deployment engine's dry run: the roadblock
// capability pool (section 2b's flag, mask 8) resolves to the
// patrol-family car units only, a fresh deployment record
// starts clean, and the first automatic allowance shares the
// level clock's first step (90 s — the first auto block is a
// level-2 block by construction).
bool PursuitDeploySelfTest() {
    bool ok = true;
    if (!BackupTypeFlag(kBkLocalPatrol, 8)) ok = false;
    if (!BackupTypeFlag(kBkStatePatrol, 8)) ok = false;
    if (!BackupTypeFlag(kBkK9, 8)) ok = false;
    if (BackupTypeFlag(kBkBike, 8)) ok = false;
    if (BackupTypeFlag(kBkLocalSWAT, 8)) ok = false;
    if (BackupTypeFlag(kBkAmbulance, 8)) ok = false;
    if (BackupTypeFlag(kBkLocalAir, 8)) ok = false;
    PursuitState fresh;
    if (fresh.depStage != 0 || fresh.level != 1 ||
        fresh.depSlot[0] != -1 || fresh.depSlot[1] != -1 ||
        fresh.depPropCount != 0 || fresh.lastDeployAt != 0)
        ok = false;
    if (kPuFirstAutoMs != kPuLevelClockMs) ok = false;
    return ok;
}
// (6) PUR-02 multi-suspect decisions (native-free): the cap
// matches the custody registry's, a fresh state holds no
// live suspect and no primary, the free-slot pick fills in
// order and refuses a full array, and the D3 primary rule —
// the current primary holds while live; on his resolution
// the longest-live remaining suspect (earliest latch, lowest
// slot on a tie) takes over; nobody live, no primary.
bool PursuitMultiSelfTest() {
    bool ok = true;
    if (kPuSuspectCap != kCustodyCap) ok = false;
    PursuitState fresh;
    if (fresh.primary != -1) ok = false;
    for (int32_t i = 0; i < kPuSuspectCap; ++i)
        if (fresh.suspects[i].live) ok = false;
    PursuitSuspect s[kPuSuspectCap];
    if (PursuitFreeSlotIn(s, kPuSuspectCap) != 0) ok = false;
    if (PursuitPickPrimaryIn(s, kPuSuspectCap, -1) != -1)
        ok = false;
    s[0].live = true;
    s[0].latchedAt = 1000;
    s[2].live = true;
    s[2].latchedAt = 500; // latched earlier, higher slot
    // Free slot: the first hole, in order.
    if (PursuitFreeSlotIn(s, kPuSuspectCap) != 1) ok = false;
    // Current primary holds while live — even against an
    // earlier-latched suspect (D3: first-latched is primary
    // BECAUSE he latched first; the pick only runs at a
    // resolution, where the current is already dead).
    if (PursuitPickPrimaryIn(s, kPuSuspectCap, 0) != 0)
        ok = false;
    // Handover: longest-live wins over slot order.
    if (PursuitPickPrimaryIn(s, kPuSuspectCap, -1) != 2)
        ok = false;
    // A stale current (resolved) is not kept.
    if (PursuitPickPrimaryIn(s, kPuSuspectCap, 1) != 2)
        ok = false;
    // Tie on latch time: the lowest slot takes it.
    s[1].live = true;
    s[1].latchedAt = 500;
    if (PursuitPickPrimaryIn(s, kPuSuspectCap, -1) != 1)
        ok = false;
    // Full array: no free slot.
    s[3].live = true;
    if (PursuitFreeSlotIn(s, kPuSuspectCap) != -1) ok = false;
    return ok;
}

