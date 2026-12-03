#pragma once
// Callouts declarations (extracted from core.h, LSPDNX Phase 2
// step 6e): the callout descriptor/scene/state types, the
// build-step enums, the store pack/unpack prototypes, the
// externs and the callout + blip-graveyard prototypes. The
// descriptor/zone DATA lives in callout_tables.h; CalloutStore
// (in-class bodies) is position-pinned and stays in core.h -
// a forward declaration lives here for its extern. Definitions:
// callouts.cpp + core.cpp (state storage).

struct CalloutStore;

constexpr uint32_t kStoreTagCallouts = 0x4C585041u; // LXP10
constexpr int32_t kCoBuildMaxSteps = 8;
constexpr int32_t kCoRoleBody = 4;    // A3 casualty (never freed)

struct CalloutDesc {
    const char* name;
    int32_t tier;      // 1 = Tier 1 launch, 2 = Tier 1.5
    int32_t arch;      // kCoArch*
    int32_t variant;   // the archetype builder's variant
    int32_t code;      // dispatch code (2 / 3) — card text
    int32_t region;    // 0 any, 1 city only, 2 county only
    int32_t weight;    // weighted pick within the eligible pool
    uint32_t flags;    // kCoFlag*
    int32_t spot;      // Tier B named-spot type: 0 none,
                       // 1 store, 2 bank (kCalloutSpots* tables)
    int32_t h0, h1;    // Tier B time window [h0, h1) local
                       // hours; h0 < 0 = no window
    int32_t sheet = -1; // Tier 4 (CHOREOGRAPHY-PREP section 4.1):
                       // index into the beat-sheet table
                       // (ChoreoSheetAt), -1 = no sheet. The
                       // descriptor's arch becomes the sheet
                       // scene's DEGRADE target, not its driver.
};

// --- Tier 4 choreography (docs/CHOREOGRAPHY-PREP.md sections
// 3-4): the Scene Director's beat-sheet format as data. A sheet
// is a static array of ChoreoBeat ROWS; rows sharing a `beat`
// number form one beat (issued together, one tick), and a beat
// may carry a second run of rows with twin = true — the grade-1
// fallback issuance for a grade-2 (synchronized-scene) beat,
// used when the sync issuance cannot be made or dies early.
// Every beat has exactly one scene-level row (slot ==
// kSlotNone) carrying the beat's advance condition, its
// mandatory timeout and its abort answers; issuance rows repeat
// the same timeout value (the format invariant the self-test
// asserts row by row).
enum ChoreoSlot : int32_t {
    kSlotPrincipal = 0, // the person the call is about
    kSlotSecond    = 1, // counterpart (victim / partner / hostage)
    kSlotThird     = 2,
    kSlotFourth    = 3,
    kSlotVeh0      = 4, // vehs[0]
    kSlotVeh1      = 5, // vehs[1]
    kSlotPlayer    = 6, // never tasked; distance/event source only
    kSlotNone      = -1
};

enum ChoreoAction : int32_t {
    kBeatNone        = 0,
    kBeatAnim        = 1, // TASK_PLAY_ANIM(slot, dict, clip)
    kBeatSyncScene   = 2, // slot joins the beat's synced scene
                          // with (dict, clip); the beat's first
                          // sync row creates the scene, section 3.3
    kBeatTaskGoTo    = 3, // TASK_GO_TO_ENTITY(slot, iparam2 slot)
    kBeatTaskDrive   = 4, // TASK_VEHICLE_DRIVE_WANDER on a veh
                          // slot (driver = iparam2 ped slot)
    kBeatTaskGeneric = 5, // iparam = ChoreoGeneric kind
    kBeatWait        = 6, // hold current tasks; advance only
    kBeatFx          = 7, // a CalloutBuildFx-shaped effect:
                          // iparam = kCoFx* kind, uparam payload
    kBeatReleaseSlot = 8, // the Director's claim on the slot
                          // ends (prep section 3.2 / D3)
    kBeatObjective   = 9  // set the panel objective line (clip
                          // carries the text on an objective row)
};

enum ChoreoGeneric : int32_t {
    kGenNone        = 0,
    kGenHandsUp     = 1, // TASK_HANDS_UP(slot, iparam2 ms, officer)
    kGenAimAtPlayer = 2, // TASK_AIM_GUN_AT_ENTITY(slot, officer)
    kGenAimAtSlot   = 3, // TASK_AIM_GUN_AT_ENTITY(slot, iparam2)
    kGenFlee        = 4, // CalloutFleePed (the probed smart flee)
    kGenCombat      = 5, // CalloutCombatPed vs the officer
    kGenStandStill  = 6, // TASK_STAND_STILL(slot, iparam2 ms)
    kGenLeaveVeh    = 7, // TASK_LEAVE_VEHICLE(slot, its vehicle)
    kGenFacePlayer  = 8, // TASK_TURN_PED_TO_FACE_ENTITY(officer)
    kGenClearTasks  = 9  // CLEAR_PED_TASKS(slot)
};

enum ChoreoAdvance : int32_t {
    kAdvNone      = 0, // never on its own: timeout/interruption
    kAdvTime      = 1, // now - beatAt >= iparam (ms)
    kAdvDistLt    = 2, // player within fparam (m) of advSlot
    kAdvDistGt    = 3, // advSlot farther than fparam (m) from anchor
    kAdvPhase     = 4, // synced-scene phase >= fparam (grade 2)
    kAdvAnimDone  = 5, // advSlot's issued clip finished/inactive
    kAdvEvent     = 6, // iparam = ChoreoEvent kind, on advSlot
    kAdvTaskState = 7  // GET_IS_TASK_ACTIVE(advSlot, iparam)
};

enum ChoreoEvent : int32_t {
    kEvNone          = 0,
    kEvDamaged       = 1, // health below the beat-entry snapshot
    kEvArrivedAnchor = 2, // advSlot within 3 m of the anchor
    kEvCustodyClaim  = 3, // advSlot has an ARRESTED custody entry
    kEvEnteredVeh    = 4, // advSlot is in any vehicle
    kEvExitedVeh     = 5  // advSlot is in no vehicle
};

enum ChoreoAbort : int32_t { // a beat's answer to section 3.4
    kAbortFree      = 0, // clear tasks; archetype owns the actor
    kAbortFlee      = 1, // issue the archetype flee, then free
    kAbortSkip      = 2, // timeout only: advance as if fired
    kAbortDegrade   = 3, // DEGRADE_TO_ARCHETYPE, whole sheet
    kAbortEndScene  = 4  // CalloutEndScene(iparam outcome, card)
};

// Sync-row iparam bits: the TASK_SYNCHRONIZED_SCENE playback
// flags (commands_task.sch:56-69: USE_PHYSICS = 1,
// DONT_INTERRUPT = 4) plus the Director's own loop bit.
constexpr int32_t kSyncFlagLoopBit = 256;

struct ChoreoBeat {
    int32_t beat;      // logical beat number (rows group by it)
    bool twin;         // fallback-twin run of the beat
    int32_t slot;      // ChoreoSlot (kSlotNone = scene-level row)
    int32_t action;    // ChoreoAction
    const char* dict;  // anim/sync rows only (0 otherwise);
                       // objective rows carry text in `clip`
    const char* clip;  // anim/sync rows; objective text otherwise
    int32_t iparam;    // action/advance/abort payload
    int32_t iparam2;   // secondary payload (generic target/duration)
    uint32_t uparam;   // Fx payload (weapon hash)
    float   fparam;    // distance / phase payload
    int32_t advance;   // ChoreoAdvance (scene-level row)
    int32_t advSlot;   // slot the advance condition reads
    uint32_t timeoutMs; // MANDATORY, in [1000, 60000] (prep 3.5)
    int32_t onTimeout; // ChoreoAbort (kAbortSkip = advance)
    int32_t onAbort;   // ChoreoAbort for interruptions on this
                       // beat's slots
};

struct ChoreoSheet {
    const char* name;        // == the descriptor's name
    int32_t degradeArch;     // kCoArch* — section 3.4's fallback
    const ChoreoBeat* beats; // static const row table
    int32_t beatCount;       // logical beats (not rows)
    int32_t rowCount;        // rows in the table
    int32_t grade;           // 1 or 2 (2 iff any row is sync)
    // The staged cast the planner builds for this sheet (the
    // registry budget is the cap: 4 peds / 2 vehicles, D2).
    int32_t pedCount;        // ped slots 0..pedCount-1
    int32_t vehCount;        // veh slots 0..vehCount-1
    int32_t roles[4];        // registry role per ped slot
    uint32_t pedModel[4];    // 0 = civilian pool roll
    uint32_t vehModel[2];    // 0 = civilian pool roll
    uint32_t weapon[4];      // per-slot weapon hash (0 = none)
    bool seatPrincipal;      // slot 0 spawns seated in vehs[0]
};

struct CalloutStoreData {
    int32_t frequency; // default Normal (1) applied at adopt
    int32_t responded;
    int32_t offered;
    int32_t code4s;
};
void CalloutPack(const CalloutStoreData& d, uint32_t* w, int32_t& n);
bool CalloutUnpack(const uint32_t* w, int32_t n, CalloutStoreData& d);

struct CalloutLockedDesc {
    const char* name;
    int32_t tier;     // roster tier: 3 or 4
    const char* lock; // the lock reason the row shows (0b)
};

struct CalloutBuildFx {
    int32_t kind;   // kCoFxNone when empty
    int32_t target; // step index whose handle the effect uses
    uint32_t uparam;
    int32_t iparam;
    float fparam;
};

struct CalloutBuildStep {
    int32_t kind; // CoStepKind
    uint32_t model;
    float x, y, z; // spawn position (seat steps: read from the
                   // target vehicle at execution, as
                   // CalloutSeatDriver did)
    float heading;
    int32_t role;      // peds: registry role
    bool engineOn;     // vehicles
    int32_t seatTarget; // seat steps: the vehicle step index
    int32_t cat;        // props: TM catalog index
    CalloutBuildFx fx[3];
};

struct CalloutScene {
    bool used;
    int32_t descIdx;
    int32_t arch;    // resolved archetype (alarm rolls land
                     // here; the descriptor stays the skin)
    int32_t variant; // resolved variant
    float ax, ay, az; // the scene spot (floats, never a
                      // Vector3 member: Vector3 has a user
                      // ctor, and a Vector3 in a global struct
                      // would emit a dynamic initializer)
    float heading;
    // Behaviour fix 6 (2026-11-14, D2): when edge is set,
    // ax/ay/az hold the resolved road-EDGE anchor (beside
    // the road node, where the people stand) and nx/ny/nz
    // keep the raw node the spot picker chose — a mixed
    // scene's vehicle steps still anchor on the node (the
    // car stays in the lane). No edge: nx/ny/nz mirror the
    // anchor and carry no meaning.
    float nx, ny, nz; // the raw road node (edge scenes)
    bool edge;        // ax/ay/az are the road-edge anchor
    // Behaviour fix 8 (2026-11-14): live world-object
    // discovery (bench / ATM) — the found world's own
    // object handle (a borrowed world entity, never
    // registered/owned), the discovery state (0 pending,
    // 1 found, 2 concluded missed), and the retry band
    // already spent (0 none, 1 the 220 m band, 2 the
    // final 120 m band). Plain members, like every other
    // scene field: the funnel's struct reset clears them.
    int32_t objHandle;
    int32_t objState;
    int32_t objBand;
    // Approach-band latch (Hostage render-thread crash,
    // 2026-11-15): the band already stamped into
    // callout-phase.txt while the scene is live and
    // unarrived (0 none, 1 <=220 m, 2 <=120 m, 3 <=50 m).
    // Plain member, like every other scene field: the
    // funnel's struct reset clears it.
    int32_t phaseBand;
    // Entity watch (third render-thread crash, 2026-11-15):
    // the last-known state of each scene entity, so the
    // tick can name the exact moment one goes dead or
    // invalid — 0 unseen, 1 alive, 2 dead, 3 gone (GUID
    // invalid). Slots 0..3 are peds[0..3], 4..5 are
    // vehs[0..1]. Plain member, like every other scene
    // field: the funnel's struct reset clears it.
    int32_t entWatch[6];
    // Distance fix (fourth render-thread crash, 2026-11-15):
    // the last-known position of each scene entity while it
    // existed, so the loss line can name the officer-to-
    // ENTITY distance — the Stolen Cop Vehicle loss read
    // dist=446 to an anchor the car had left, and the car
    // cruises at 18 m/s, so the anchor distance said
    // nothing about where the car actually was. Recorded
    // by the watch while the entity exists; (-1) in the
    // loss line means no position was ever recorded (the
    // entity was already gone at the first post-build tick).
    // Plain member, like every other scene field: the
    // funnel's struct reset clears it.
    float entPos[6][3];
    int32_t stage;   // builder-defined progress
    uint32_t stageAt;
    uint32_t startedAt;
    // CF-2 (custody audit CC-F2): the Prison Transport claim
    // latch — the subject's persona seed and the claim time
    // (CalloutNow ms), written when the F-1 claim moves the
    // scene to stage 2. The stage-2 end poll compares the
    // custody last-booking stamp against them, so entry-gone
    // alone no longer ends the scene as an arrest. Plain
    // members, like every other scene field: the funnel's
    // struct reset clears them.
    uint32_t claimSeed;
    uint32_t claimAt;
    uint32_t deadline; // 12-minute hard timeout
    Blip blip;
    bool blipProven; // the keeper's once-per-scene sprite
                     // readback latch (2026-11-14 hardening);
                     // the funnel's struct reset clears it
    Blip fleeBlip; // blip variety N2 (2026-11-14): the fleeing
                   // car's own mark while a chase scene stands
                   // pre-latch (stages 21/22); retires at the
                   // pursuit latch or with the scene
    Ped peds[4];
    int32_t roles[4];
    Vehicle vehs[2];
    int32_t propCount; // TM placed handles in props[]
    int32_t props[8];
    // Service tow (A4): scene-local, on the section 20 pattern.
    Vehicle svcVeh;
    Ped svcPed;
    int32_t svcStage; // 0 none, 1 en route, 2 attaching,
                      // 3 departing, 4 loading (B-01)
    uint32_t svcAt;
    // Scratch (builder-defined; documented per archetype).
    float f[6];
    uint32_t dwellMs;      // A5 duty / A6 supervisor dwell
    bool overspeedSeen;    // A5 speed trap
    int32_t stopsSeen;     // A5 speed trap
    bool arrived;
    int32_t a2Sit;   // A2 armed single (behaviour fix 1,
                     // 2026-11-14): the situation rolled at
                     // plan time (kA2Sit*) — its execution
                     // waits for the on-foot rings
                     // (CalloutA2SingleTick), and the arrest
                     // gate reads it with stage
                     // (CalloutA2ArrestGated). Behaviour fix 4
                     // (2026-11-14): the A6 borrowers —
                     // Poaching and Warrant For Arrest —
                     // store their borrowed situation here
                     // too (CalloutA6EngageTick executes it).
                     // 0 for every other scene.
    int32_t a2PairSit; // A2 pair (behaviour fix 3,
                     // 2026-11-14): the Fight / Shots Fired
                     // situation rolled at plan time
                     // (kA2PairSit*) — the violence branches
                     // execute at spawn (kCoFxCombatAt), the
                     // rest at arrival (CalloutA2Engage).
                     // 0 for every other scene.
    uint32_t awayAt; // abandon tracking (0 = in range)
    bool abandonArmed; // abandon arming (2026-11-15): the
                       // 650 m / 10 s rule fires only once the
                       // officer has first come within 650 m of
                       // the scene — a named store / MVA spot
                       // may anchor up to 1200 m away at
                       // accept, and an unarmed rule cleared
                       // the call while he was legitimately
                       // driving to it. No NSDMI (see the
                       // sheetIdx note below): CalloutScene{}
                       // zeroes it at accept.
    bool cruise;     // behaviour fix 7 (2026-11-14): the
                     // scene's vehicle spawned already
                     // driving (kCoFxCruise) and the cruise
                     // still stands — the tick measures
                     // arrival/abandon to the vehicle and
                     // the flee mark's keeper supervises the
                     // car. Cleared when the encounter
                     // resolves the motion: the chase latch
                     // (stage leaves 0) or the cruising
                     // pair's pull-up at arrival.
    // Scene Director state (Tier 4 choreography, prep section
    // 3.1): rides this struct exactly like the tow block; the
    // funnel's struct reset clears it with everything else.
    // sheetIdx carries NO NSDMI on purpose: a default member
    // initializer here would give g_co a dynamic initializer
    // (an .init_array the NRO post-check forbids). It is
    // assigned unconditionally at CalloutAccept from the
    // descriptor's sheet field (-1 for every non-sheet call)
    // before any reader can see the scene.
    int32_t sheetIdx;      // sheet table index, -1 = none
    int32_t beatIdx;       // current logical beat
    uint32_t beatAt;       // the beat's entry time (timeouts
                           // read it)
    int32_t syncScene;     // live grade-2 scene id, 0 = none
    bool choreoTwin;       // current beat runs its twin run
    bool choreoStarted;    // beat 0 has been entered
    uint32_t choreoRetired;  // slot bitmask: struck from sheet
    uint32_t choreoReleased; // slot bitmask: ReleaseSlot done
    int32_t choreoHealth[4]; // per-slot health at beat entry
                             // (the damaged-event snapshot)
    char choreoObjective[96]; // kBeatObjective's panel line
    // Staged build state (B-01; see the plan/executor block).
    CalloutBuildStep buildSteps[kCoBuildMaxSteps];
    int32_t buildHandles[kCoBuildMaxSteps]; // per-step results
    int32_t buildCount;
    int32_t buildIdx;   // the step currently streaming in
    int32_t buildPhase; // CalloutBuildPhase
    bool buildRequested; // buildSteps[buildIdx] is requested
    uint32_t buildStepAt;   // per-model deadline (2 s)
    uint32_t buildStartAt;  // overall deadline base (20 s)
    bool buildAcceptPending; // finish the accept on completion
    bool buildTowAbort;      // tow veh step failed: no dispatch
};

struct CalloutsState {
    int32_t state; // kCoIdle
    bool available; // session flag (Dispatch page row 0)
    CalloutStoreData data;  // persisted (mirrors the store)
    bool storeLoaded;
    // Pending offer.
    int32_t offerDesc;
    int32_t offerArch;    // resolved at offer time (alarm
    int32_t offerVariant; // rolls + A8 conversions)
    char offerZone[48];  // zone display at offer time
    char sceneSpotName[64]; // Tier B: the named place the
                            // accepted scene anchored at
                            // ("" when a road node served)
    // Tier B (B3): the offer card's RP detail line, prebuilt
    // at stage time; CalloutPostCard mode 0 reads it when it
    // posts the offer card.
    char offerDetail[112];
    uint32_t offerExpiresAt;
    // The offer card's feed handle (his amendment,
    // 2026-11-14): the mode-0 post's returned script ID,
    // captured at stage time so a decline can retire the
    // card in the same frame the offer clears
    // (THEFEED_REMOVE_ITEM — the single-instance feed
    // family's proven pattern in core.cpp). The posted
    // flag mirrors those helpers' discipline: presence is
    // its own bool, never a test on the ID's value.
    int32_t offerCardHandle;
    bool offerCardPosted;
    // The staged offer's A/B box rect, computed at stage
    // time from the card's own composed lines (see
    // CalloutOfferBoxRect) — the per-frame draw reads
    // these, never fixed constants.
    float offerBoxX;
    float offerBoxW;
    float offerBoxTop;
    bool offerBtnBlock; // A/B swallow latch: set while a
    // competing UI context owns A/B, cleared only once both
    // buttons are seen released with no UI up — the press that
    // closes a menu/shell must not also answer the offer
    // (the A/B response round, 2026-10-19).
    uint32_t nextOfferAt; // cadence / cooldown clock
    int32_t lastDesc;    // anti-repeat (first-frame init -1)
    // Anti-repeat ring (coherence Tier S, S11): the last 6
    // STAGED descriptor indices, newest last. CalloutPickDesc
    // excludes the ring's exact indices and cools down any
    // (arch, variant) seen in the newest 3 — the old 1-deep
    // last-index exclusion let the same scene return under a
    // rotating name.
    int32_t recentDesc[6];
    // S9: set when a live felony warrant subject is let go, so
    // the Code 4 card can say the warrant is still outstanding.
    bool cardWarrantLive;
    // The live scene.
    CalloutScene scene;
    // Menu context.
    bool pageOpen;    // the Callout page is/was wanted
    uint32_t promptAt;    // interaction prompt throttle
    uint32_t tickAt;      // the 500 ms scene-tick clock
    // Callout Manager (prep 0b): the temporary page's view
    // state — the filter (0 All, 1..5 tiers 1/1.5/2/3/4,
    // 6..13 archetypes A1..A8) and the filtered-list index of
    // the first displayed entry (the window scroll).
    int32_t mgrFilter;
    int32_t mgrFirst;
    // Probes (first frame).
    bool probed;
    bool hasMsgText;  // END_TEXT_COMMAND_THEFEED_POST_
                              // MESSAGETEXT registered
    bool hasMsgTextTu; // END_TEXT_COMMAND_THEFEED_POST_
                              // MESSAGETEXT_TU registered (the
                              // timeMultiplier variant)
    bool hasZoneName; // GET_NAME_OF_ZONE registered
    // Panel (prebuilt by the 500 ms tick; drawn per-frame).
    char panelTitle[96];
    char panelLine[96];
    // Scene-blip burial (the lifecycle's tail, 2026-10-21):
    // the handle CalloutEndScene's one-tick burst could not
    // remove, recorded at the ending; CalloutsTick grinds it
    // with the verified sweep remove until the game agrees it
    // is gone. 0 = no burial pending.
    Blip buryBlip;
    uint32_t buryAt;
};

struct CalloutNatives {
    bool msgText;  // END_TEXT_COMMAND_THEFEED_POST_
                           // MESSAGETEXT (advanced feed card)
    bool msgTextTu; // END_TEXT_COMMAND_THEFEED_POST_
                           // MESSAGETEXT_TU (timeMultiplier)
    bool feedRemove; // THEFEED_REMOVE_ITEM
    bool zoneName; // GET_NAME_OF_ZONE
    bool nodeHead; // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
    bool combat;   // TASK_COMBAT_PED
    bool flee;     // TASK_FLEE_FROM... via TASK_REACT_
                           // AND_FLEE_PED host row (g_sn.flee)
    bool hazards;  // SET_VEHICLE_INDICATOR_LIGHTS
    bool engineHealth; // SET_VEHICLE_ENGINE_HEALTH
    bool doorOpen;     // SET_VEHICLE_DOOR_OPEN
    bool combatHated;  // SET_PED_RELATIONSHIP_GROUP_HASH
    bool wanderArea;   // TASK_WANDER_IN_AREA
    bool clockHours;   // GET_CLOCK_HOURS (Tier B time windows)
    bool safeCoord;    // GET_SAFE_COORD_FOR_PED (behaviour
                       // fix 6: the road-edge resolution)
    bool groundZ;      // GET_GROUND_Z_FOR_3D_COORD (fix 6's
                       // shoulder fallback snap)
    bool closestObj;   // GET_CLOSEST_OBJECT_OF_TYPE
                       // (behaviour fix 8: the live bench /
                       // ATM discovery)
    // Tier 4 choreography (prep section 7's census): the
    // synchronized-scene family's SECURE core (each verified in
    // the SDK header + the host native index, registered =
    // true; the ABSOLUTE pair is registered = false there and
    // is designed OUT — it has no probe and no call site) plus
    // the grade-1 issuance helpers the beat actions reuse.
    bool syncCreate;   // CREATE_SYNCHRONIZED_SCENE
    bool syncTask;     // TASK_SYNCHRONIZED_SCENE
    bool syncRunning;  // IS_SYNCHRONIZED_SCENE_RUNNING
    bool syncPhase;    // GET_SYNCHRONIZED_SCENE_PHASE
    bool syncLooped;   // SET_SYNCHRONIZED_SCENE_LOOPED
    bool syncDetach;   // DETACH_SYNCHRONIZED_SCENE
    bool syncEntAnim;  // PLAY_SYNCHRONIZED_ENTITY_ANIM
    bool syncStopEnt;  // STOP_SYNCHRONIZED_ENTITY_ANIM
    bool playAnim;     // TASK_PLAY_ANIM
    bool reqDict;      // REQUEST_ANIM_DICT
    bool hasDict;      // HAS_ANIM_DICT_LOADED
    bool aimGun;       // TASK_AIM_GUN_AT_ENTITY
    bool taskActive;   // GET_IS_TASK_ACTIVE
    bool playingAnim;  // IS_ENTITY_PLAYING_ANIM
};

struct CalloutLogState {
    int32_t offered;  // dispatch cards posted this session
    int32_t accepted; // offers taken (Y) this session
    int32_t code4;    // scenes resolved to Code 4 this session
    int32_t arrested; // scenes ending in a custody claim
};

enum CalloutState : int32_t {
    kCoIdle = 0,  // no offer pending, no scene
    kCoOffer = 1, // the dispatch card is up (~30 s window)
    kCoActive = 2 // a scene is live
};

enum CalloutBuildPhase : int32_t {
    kCoBuildNone = 0,  // no staged build in flight
    kCoBuildScene = 1, // the archetype scene build
    kCoBuildProps = 2, // the A5 duty props
    kCoBuildTow = 3    // the scene tow (veh + driver)
};

enum CoStepKind : int32_t {
    kCoStepPed = 0,    // scene ped (registered, role)
    kCoStepVeh = 1,    // scene vehicle (registered)
    kCoStepSeat = 2,   // ped seated into a vehicle step's handle
    kCoStepProp = 3,   // TM duty prop (registered placed + scene)
    kCoStepTowVeh = 4, // tow truck (svcVeh on completion)
    kCoStepTowPed = 5  // tow driver (unregistered, seated)
};

enum CoFxKind : int32_t {
    kCoFxNone = 0,
    kCoFxWeapon = 1,       // GIVE_WEAPON_TO_PED(target, uparam)
    kCoFxArmour = 2,       // SET_PED_ARMOUR(target, iparam)
    kCoFxHealth = 3,       // SET_ENTITY_HEALTH(target, iparam)
    kCoFxEngineHealth = 4, // SET_VEHICLE_ENGINE_HEALTH (con-gated)
    kCoFxTyreBurst = 5,    // SET_VEHICLE_TYRE_BURST front (tmn-gated)
    kCoFxDoorOpen = 6,     // SET_VEHICLE_DOOR_OPEN hood (con-gated)
    kCoFxHazards = 7,      // both indicator calls (con-gated)
    kCoFxPersonaF0 = 8,    // s.f[0] = PersonaEnsureSlot(target)
    kCoFxFlagStolen = 9,   // CalloutFlagStolen(target veh)
    kCoFxHandsUp = 10,     // TASK_HANDS_UP(target, 60 s, officer)
    kCoFxWander21 = 11,    // TASK_VEHICLE_DRIVE_WANDER + stage 21
    kCoFxLightsOff = 12,   // SET_VEHICLE_LIGHTS FORCE_OFF (the
                           // headlight system's probed pair)
    kCoFxWanderPed = 13,   // TASK_WANDER_IN_AREA(target, the
                           // scene anchor, fparam = radius)
    kCoFxAimAt = 14,       // TASK_AIM_GUN_AT_ENTITY(target,
                           // buildHandles[iparam], -1): the
                           // target step's ped aims at the
                           // iparam step's ped, indefinitely
    kCoFxCombatAt = 15,    // CalloutCombatPed(target,
                           // buildHandles[iparam]): the
                           // target step's ped fights the
                           // iparam step's ped (a pair
                           // fighting each other from spawn)
    kCoFxWanderFwd = 16,   // TASK_WANDER_IN_AREA(target, a
                           // point iparam metres ahead of
                           // the target's own spawn along the
                           // scene heading, fparam = radius):
                           // the stalking victim walks ahead
    kCoFxVandalAnim = 17,  // the vandal works his car over:
                           // face buildHandles[iparam] (the
                           // vehicle step) + a looping
                           // TASK_PLAY_ANIM at it
    kCoFxArgueAnim = 18,   // behaviour fix 5: a looping
                           // argue / gesture TASK_PLAY_ANIM
                           // (iparam picks the clip: 0 the
                           // talker, 1 the arguer)
    kCoFxDrunkAnim = 19,   // behaviour fix 5: a looping
                           // drunk idle TASK_PLAY_ANIM over
                           // the ped's loiter
    kCoFxSleepAnim = 20,   // behaviour fix 5: a looping
                           // lying TASK_PLAY_ANIM (the Park
                           // Bench Sleeper, flat on his back)
    kCoFxWoundedAnim = 21, // behaviour fix 5: a looping
                           // wounded sitting idle
                           // TASK_PLAY_ANIM (the Injured Cop)
    kCoFxWorkAnim = 22,    // behaviour fix 5: a looping work
                           // TASK_PLAY_ANIM (iparam picks the
                           // job: 0 clipboard, 1 direct
                           // traffic)
    kCoFxCruise = 23,      // behaviour fix 7: TASK_VEHICLE_
                           // DRIVE_WANDER on the target step's
                           // vehicle at fparam speed (traffic
                           // style) + s.cruise — the scene's
                           // car is already moving at spawn.
                           // Deliberately NOT kCoFxWander21:
                           // no stage is set, so the scene
                           // keeps stage 0 and its shipped
                           // arrival triggers.
    kCoFxFleeFrom = 24     // behaviour fix 8: TASK_SMART_
                           // FLEE_PED(target, the iparam
                           // step's ped, 10 m, -1) — the
                           // target step's ped flees its
                           // attacker (the knife victim,
                           // PC's AttackOtherPed).
};

// Behaviour fix 8 (2026-11-14): the kCoFxAimAt sentinel —
// iparam == kCoAimSceneObject aims at the scene's discovered
// world object (s.objHandle) instead of a build step's ped
// (the ATM robber working the real machine).
constexpr int32_t kCoAimSceneObject = -1;

extern CalloutStore* g_calloutStore;
extern CalloutsState g_co;
extern CalloutNatives g_con;
extern CalloutLogState g_calloutLog;

bool CalloutBusy();
void CalloutNoteOverspeed(float x, float y);
bool CalloutHolds();
bool CalloutPageAvailable();
// Pullover block (2026-11-15, his order): true while a
// dispatch callout is live and unarrived — accepted, officer
// en route to the scene. Reads the scene's own flags
// (state, used, arrived); no new tracker.
bool CalloutEnRoute();
// Merged display (2026-11-15, his order: "instead of having
// callout and pursuit, when they show at the same time just
// mix them together as one"): true while the live callout
// box AND the pursuit panel would both stand this frame —
// in that state CalloutsTick draws ONE merged text block
// (the box's rows + the panel's rows) at the box's anchor
// and PursuitDrawPanel stands down. Either surface alone
// draws exactly as before.
bool CalloutPursuitMerged();
int32_t CalloutMenuRowCount();
void CalloutMenuActivateRow(int32_t row);
int32_t CalloutMgrMenuRowCount();
void CalloutMgrMenuTick();
bool CalloutsTableSelfTest();
bool CalloutsStoreSelfTest();
bool CalloutsMachineSelfTest();
bool CalloutMgrSelfTest();
bool CalloutChoreoSelfTest();
bool CalloutChoreoMachineSelfTest();
int32_t ChoreoSheetCount();
const ChoreoSheet& ChoreoSheetAt(int32_t idx);
void BlipGraveyardForget(Blip h);
void CalloutsTick();
void CalloutStrCpy(char* dst, int32_t cap, const char* src);
int32_t CalloutRand(int32_t lo, int32_t hi);
Ped CalloutRolePed(int32_t role);
bool CalloutNameHas(const char* name, const char* needle);
bool CalloutOpenCarryHitClause(bool carries, bool licensed,
                               bool wanted);
// BF1 (B-12): the callout's combat helper, reused by the
// pursuit's on-foot fight branch (callouts.cpp).
void CalloutCombatPed(Ped p, Ped officer);
// A2 behaviour fix 1 (2026-11-14): the armed single's
// situation, rolled once at plan time with the shipped
// arrival odds (45 surrender / 30 flee / 25 combat) and
// executed on PC's on-foot rings instead of at the
// arrival latch.
enum A2Situation : int32_t {
    kA2SitNone = 0,
    kA2SitSurrender = 1,
    kA2SitFlee = 2,
    kA2SitCombat = 3,
};
enum A2RingAction : int32_t {
    kA2RingNone = 0,
    kA2RingFlee = 1,
    kA2RingCombat = 2,
    kA2RingSurrender = 3,
};
// The pure ring decision: situation + officer-to-subject
// distance + on-foot in, action out. PC's geometry
// (Assorted Callouts' PersonWithKnife.cs): the flee
// situation fires inside 15 m; combat inside 8.5 m;
// surrender inside 10 m — every ring on foot only.
int32_t CalloutA2RingAction(int32_t sit, float dist,
                            bool onFoot);
// The pure arrest gate (PC's SetPedCantBeArrestedByPlayer
// in stage terms): it stands while a rolled situation is
// unresolved — and resolution IS the stage leaving 0
// (1 surrender / 2 flee / 3 combat, the Drop verb's
// outcomes included).
bool CalloutA2ArrestGated(int32_t sit, int32_t stage);
// A6 behaviour fix 4 (2026-11-14): Warrant For Arrest
// borrows the A2 engage with StarkillerVv's flee-heavy
// weights (D7: 55 run / 25 give up / 20 fight) — the pure
// roll table. Poaching borrows A2's own table instead
// (CalloutA2PickSituation).
int32_t CalloutA6WarrantSituationFor(int32_t roll);
// Traffic Stop Backup family situations (resolution fix
// F-3, 2026-11-15): rolled ONCE at the arrival latch and
// stored in the scene's f[1] scratch. Warrant — the
// guarantee writes the driver wanted, the page's Arrest
// Driver row claims him, the threat sweep resolves him;
// Flee — the driver runs into the chase latch; Comply —
// the stopping officer concludes his stop and the driver
// drives off (the drive-off completion ends the scene).
enum CoTsbSituation : int32_t {
    kCoTsbNone = 0,
    kCoTsbWarrant = 1,
    kCoTsbFlee = 2,
    kCoTsbComply = 3,
};
// The pure roll table (warrant 40 / flee 20 / comply 40).
int32_t CalloutTsbSituationFor(int32_t roll);
// The warrant gate (D1 applied by the machinery's shape):
// only the flee / combat draws are gated, and only while
// the borrowed engage stands unresolved — stage 0 (the
// guarantee has not landed yet) or stage 1 (its resting
// state). The surrender draw IS the comply path and is
// never gated; once Check ID lands (stage 2 comply /
// stage 3 fled) the scene's own instrument has resolved
// the approach and the gate is open whatever the roll was.
bool CalloutA6WarrantGated(int32_t sit, int32_t stage);
// Behaviour fix 5 (2026-11-14): the presentation Fx
// kinds' anim table — kind (+ iparam variant) in,
// dict / clip / ANIMATION_FLAGS out; false for any kind
// that is not a presentation anim. Every pair is cited
// from the game's own script code (the report's
// provenance table); no clip name is ever guessed.
bool CalloutFxAnimFor(int32_t kind, int32_t iparam,
                      const char*& dict, const char*& clip,
                      int32_t& flags);
// Behaviour fix 6 (2026-11-14): spawn placement (D2 —
// "Beside the road — PC way"). The spot picker's road node
// is a live traffic lane; on-foot scenes resolve their
// anchor to the road's EDGE beside the node instead. The
// classes mirror CalloutPlanScene's own branches:
//   kCoSpotKeep  — the anchor stays on the node: vehicle
//                  scenes (the subject's home is the car),
//                  the stop tableaux, sheet scenes, and the
//                  archetypes the placement audit did not
//                  flag (A3/A4/A5/A8).
//   kCoSpotFoot  — a pure on-foot scene: the anchor itself
//                  resolves to the edge; every consumer
//                  (blip, arrival, wander, rings) follows it.
//   kCoSpotMixed — subjects on foot beside a scene vehicle:
//                  the anchor resolves to the edge for the
//                  peds; the planner's vehicle steps keep
//                  the raw node (CalloutNodeAnchor).
// The classifier is pure and sees only the RESOLVED
// archetype/variant (StageOffer's rolls already landed in
// offerArch/offerVariant) plus the descriptor index (the
// planner's own descIdx seams) and the sheet index.
enum CoSpotClass : int32_t {
    kCoSpotKeep = 0,
    kCoSpotFoot = 1,
    kCoSpotMixed = 2,
};
int32_t CalloutSpotEdgeClass(int32_t arch, int32_t variant,
                             int32_t descIdx, int32_t sheetIdx);
// The resolved-edge acceptance window, pure: a candidate
// point (dx, dy, dz) metres from the road node is a road
// edge only at 2–14 m horizontal — nearer is still the
// lane, farther is a different place — and within 4 m of
// the node's height (no rooftop / underpass snaps).
bool CalloutEdgeAccept(float dx, float dy, float dz);
// Behaviour fix 7 (2026-11-14, StarkillerVv's D3 + D4):
// which resolved scenes spawn already driving, and at what
// speed — the chase family (A6 v9–16 stolen skins, A4
// v9–11 chase skins) cruises at PC's cited 18 m/s
// (StolenPoliceVehicle.cs:148); the parked pair (A4 v4
// Driving Without Lights, A4 v8 Reckless Dirt Bike) at the
// tree's own move-along 10 m/s. A6 v17 is NOT in the class:
// it already rolls via kCoFxWander21 / stage 21. Pure —
// classification and numbers only, no natives.
bool CalloutCruisesAtSpawn(int32_t arch, int32_t variant);
bool CalloutCruiseIsPair(int32_t arch, int32_t variant);
float CalloutCruiseSpeed(int32_t arch, int32_t variant);
// The flee mark's keeper band, pure: the mark rides the
// scene vehicle while the scene stands pre-latch — the
// shipped stages 21 (intercept pending) and 22 (fled
// unlatched), and, since fix 7, a stage-0 scene whose
// cruise still stands.
bool CalloutFleeBlipBand(int32_t stage, bool cruise);
// Behaviour fix 8 (2026-11-14): the callout behaviour
// programme's three leftovers, pure halves where the work
// admits one — the knife pair's two PC branches (the
// flee-situation turn-fight ring and the victim branch's
// close trigger) and the live-discovery gate (which scenes
// search the running world for a bench / ATM), plus the
// model-table accessors the boot battery pins. The two
// rings are PC's own distances from PersonWithKnife.cs:
// the fleeing knife man turns on the officer inside 8.5 m
// on foot (FleeStab); the attack branch flees inside 15 m
// on foot (AttackOtherPed), and once fleeing the turn
// ring is 10 m (the same source's second watch).
float CalloutA2TurnRing(int32_t sit);
int32_t CalloutA2VictimAction(float dist, bool onFoot);
bool CalloutObjectScene(int32_t arch, int32_t variant,
                        int32_t descIdx);
int32_t CalloutBenchModelCount();
uint32_t CalloutBenchModel(int32_t idx);
int32_t CalloutAtmModelCount();
uint32_t CalloutAtmModel(int32_t idx);
// A2 behaviour fix 3 (2026-11-14): the pair situations,
// rolled once at plan time with the shipped arrival odds —
// Fight 60 break-up / 40 fight each other; Shots Fired 40
// shoot each other / 30 shooter flees / 30 both freeze. The
// violence situations (Brawl, Shootout) execute at spawn;
// the rest execute at arrival. A brawling pair's arrival
// draws the second act instead: 60 break up / 20 scatter /
// 20 turn on the officer (the shipped 60% break-up weight
// kept; the remainder split evenly).
enum A2PairSituation : int32_t {
    kA2PairSitNone = 0,
    kA2PairSitBrawl = 1,    // fight pair: fighting from spawn
    kA2PairSitBreakup = 2,  // fight pair: facing off; arrival
                            // breaks it up (stage 1)
    kA2PairSitShootout = 3, // shots pair: shooting from spawn
    kA2PairSitFlee = 4,     // shots pair: shooter flees at
                            // arrival
    kA2PairSitFreeze = 5,   // shots pair: both freeze at
                            // arrival (stage 1)
};
enum A2PairAct : int32_t {
    kA2PairActNone = 0,
    kA2PairActBreakup = 1,
    kA2PairActScatter = 2,
    kA2PairActTurn = 3,
};
// Pure halves, pinned in the boot battery: variant + roll
// in, situation out (variants other than 2/3/4 roll no pair
// situation); roll in, second act out.
int32_t CalloutA2PairSituationFor(int32_t variant,
                                  int32_t roll);
int32_t CalloutA2PairSecondAct(int32_t roll);
// The offer card's shared lifetime (ms): at post time the
// card and the offer's answer window are both set to this
// one value, so the card, the A/B box and the offer die
// together (his rule, 2026-11-14). It sits inside the
// natural range of these cards' durations (~16.9–17.8 s),
// so the card keeps its familiar on-screen feel.
constexpr int32_t kOfferCardLifetimeMs = 17500;
// The game's own feed display-duration formulas (build
// 2699 source, GameStream.h/.cpp): a MESSAGETEXT post
// shows GAMESTREAM_SHOWTIME_MESSAGE_TEXT (13000) +
// 25 ms per body character; a TICKER post shows
// GAMESTREAM_SHOWTIME_DEFAULT (10000) + 25 ms per
// character — in both cases before any timeMultiplier.
int32_t CalloutFeedMessageTextMs(int32_t bodyLen);
int32_t CalloutFeedTickerMs(int32_t bodyLen);
// The timeMultiplier that makes a MESSAGETEXT post of
// this body length show for exactly kOfferCardLifetimeMs.
float CalloutOfferTimeMultiplier(int32_t bodyLen);
// The A/B box's height (0.006 top pad + 0.025 row): the
// rect function and the draw share this one value, so the
// lift clamp in CalloutOfferBoxRect and the drawn panel
// can never drift apart.
constexpr float kOfferBoxHeight = 0.031f;
// The A/B box rect for one staged offer, derived from the
// card the mod itself composes (the rendered subtitle /
// Call / zone / detail lines): left = the card's left
// edge, width from the longest rendered line (= the
// card's own width — same width as the dispatch card),
// top = the card's bottom edge for the composed lines'
// wrapped line count, then lifted clear of the minimap
// (his pick, 2026-11-15). Photo-calibrated — see the
// definition in callouts.cpp.
struct CalloutOfferBox { float x; float w; float top; };
CalloutOfferBox CalloutOfferBoxRect(const char* subtitle,
                                    const char* callLine,
                                    const char* zoneLine,
                                    const char* detail);
int32_t CalloutFindCitation(const char* n1, const char* n2);
int32_t CalloutFindCharge(const char* sub);
// End-reason log (resolution audit §7, 2026-11-15): every
// CalloutEndScene ending carries the reason its call site
// decided, from this 42-value enum — the reason is the
// mechanism, never derived from the outcome. The two choreo
// entries are reserved: no shipped sheet authors a beat
// EndScene answer yet, and the first one that does must not
// ship an unlogged ending. (42nd value, 2026-11-16: PF-4's
// chase-dead, appended so every existing value keeps its
// number.)
enum CoEndReason : int32_t {
    kCoEndLeave = 0, kCoEndWarn, kCoEndWarnRider, kCoEndWake,
    kCoEndCiteFiled, kCoEndTicketFiled, kCoEndArrestVerb,
    kCoEndReleaseSuspect, kCoEndLogClear, kCoEndEndDuty,
    kCoEndReportFalse,
    kCoEndDwellObserve, kCoEndDwellDuty, kCoEndSpeedtrapRule,
    kCoEndA8Dwell, kCoEndDriveoffVehGone, kCoEndDriveoffComplete,
    kCoEndTowComplete,
    kCoEndSweepDead, kCoEndSweepCustody, kCoEndSweepFled,
    kCoEndChaseArrested, kCoEndChaseWrecked, kCoEndChaseLost,
    kCoEndChaseGivenUp, kCoEndStage22Gone, kCoEndStage22Dead,
    kCoEndStage22Custody, kCoEndStage22Fled, kCoEndStage21Gone,
    kCoEndStage21Fled,
    kCoEndChoreoVanished, kCoEndChoreoFled,
    kCoEndChoreoTimeoutEnd, kCoEndChoreoAbortEnd,
    kCoEndOfficerDead, kCoEndDeadline, kCoEndAbandon,
    kCoEndDispatchEnd, kCoEndOffDuty, kCoEndBuildFail,
    kCoEndChaseDead,
    kCoEndPrisonerNotBooked,
    kCoEndReasonCount
};
const char* CalloutEndReasonName(int32_t reason);
bool CalloutPedOwned(Ped ped);
bool CalloutVehOwned(Vehicle veh);
void BlipGraveyardTick();
void CalloutMenuFooter(StrBuf& out);
void CalloutMenuRow(int32_t row, const char*& label, StrBuf& value);
void CalloutMgrMenuFooter(StrBuf& out);
void CalloutMgrMenuRow(int32_t row, const char*& label, StrBuf& value);
