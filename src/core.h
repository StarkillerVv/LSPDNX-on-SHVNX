#pragma once
// LSPDNX shared header (docs/MAIN-CPP-SPLIT-PLAN.md). Every unit
// includes this first. It carries the include set all units share,
// the shared types/enums, the extern declarations for cross-unit
// POD globals, and the prototypes for cross-unit helpers. The
// three table includes below are LOAD-BEARING, not compat:
// core.h's pinned store bodies consume their constants (the
// Phase 2 step 9 probe in STEPS.md proves removal breaks core.h).
#include "script.h"
#include "shv/settings.h"
#include "api.h"
#include "uniform_tables.h"
#include "tm_tables.h"
#include "dui_tables.h"

// ---------- early shared constants + helpers (visible to every
// type below; moved verbatim from main.cpp) ----------
constexpr int32_t kSnapWeapons = 32; // snapshot weapon capacity
constexpr uint32_t kStoreTagLastDuty = 0x4C585044u; // LXP13
constexpr uint32_t kStoreTagOutfit = 0x4C585035u;   // LXP5
inline float BitsFloat(uint32_t u) {
    float f = 0.0f;
    __builtin_memcpy(&f, &u, sizeof(f));
    return f;
}

// ---------- shared core state types + cross-unit prototypes ----------
// Verbatim from main.cpp's front matter (split step: selftest).
// The globals' definitions live in core.cpp; PushEvent /
// FindPersona / PersonaEnsureSlot are defined in core.cpp too.
inline uint32_t FloatBits(float f) {
    uint32_t u = 0;
    __builtin_memcpy(&u, &f, sizeof(u));
    return u;
}



#include "core_types.h"

// ---------- Records & Court forward declarations ---------------------------
// The CompuLite section (records stores, vehicle cache, the shell)
// lives near the end of this file, next to Run(); the persona
// generator, the pullover cores and the input ticks above it call
// into it through these declarations.
#include "records.h"
bool PlacementActive();                     // placement input gate
                                            // (stop Mark Position +
                                            // Traffic Manager
                                            // placing; defined with
                                            // the Traffic section)
                                            // (the Garage section's
                                            // vehicle selector)
bool SvcPinsSelfTest();                     // section 20 watchdog constants
bool BridgeSelfTest();                      // SirenEditor bridge: hash literals
                                            // + expansion table + text verdicts
                                            // + amendment 1's backup name form
                                            // and confirmation truth table
                                            // (pure; defined in core.cpp with the
                                            // bridge handlers)
// Radar + ALPR (Tools section, near Run()): the self-test's three
// counted checks, the CompuLite vehicle card's flag text, and the
// pullover tick's flagged-speeder preference (the radar stop link).
// Callouts (Callouts section, near Run()): the Radar/ALPR
// suspend predicate gains "callout busy" (the seam the Tools
// build named), DoorLock yields the D-pad Right press to the
// scene-interaction context the same way it yields to custody,
// and the menus reach the Dispatch page (15) and the Callout
// page (16) through these hooks.
// Tier A speed-trap seam: the radar reports each capture's
// position; a live trap counts only captures near its anchor.
int32_t DispatchMenuRowCount();
void DispatchMenuAdjustRow(int32_t row, int32_t dir);
void DispatchMenuActivateRow(int32_t row);
// Callout Manager (prep section 0b): the temporary page (22)
// off the Dispatch page — the full roster, filters, locks, and
// force-start through the shipped offer/accept path. Its tick
// is intercepted whole by MenuTick (both exits land back on
// Dispatch; no exit path leaves the menu from the page).
// Backup (Backup section, near Run()): the Dispatch page reads
// the auto-dispatch suggestion through these, CalloutAccept
// reports mapped archetypes, the Pursuit build (next in the
// queue) drives the pursuit seam, and the self-test counts the
// PHASE10 checks. The Backup menu itself (family 7) is wired
// through the menu-core hooks declared with the section.
void BackupSetPursuit(bool active, Ped suspectPed, Vehicle suspectVeh,
                      bool escalated);
// Better EMS (Backup section): the Dispatch page's second
// suggestion reads through these; casualty scenes report in
// through EmsNoteCasualties (Callouts + Pursuit hooks).
bool EmsSuggestionLive();
void EmsSuggestionAccept();
void EmsNoteCasualties(float x, float y, float z, const Ped* peds,
                       int32_t n);
// The scene-service entry (Callouts' Log & Clear dispatches
// through it, coherence Tier S S9).
bool EmsStartAt(float x, float y, float z, float h, Ped playerPed);
// F-2 (resolution audit): the EMS hospital table's nearest
// point to (x, y) — the Ambulance Escort callout's drive
// destination (the table itself stays in backup_pursuit.cpp).
void EmsNearestHospitalPoint(float x, float y, float& hx,
                             float& hy, float& hz);
bool EmsTablesSelfTest();
bool EmsComposeSelfTest();
bool EmsPatientsSelfTest();
bool EmsAbortSelfTest();
// Pursuit (Pursuit section, after Backup): the two latch points
// (the stop's flee-car outcome, callout-born chases), the Backup
// page's Pursuit rows, ToolsSuspended's suspension term, the
// Callouts scene machine's outcome mailbox, and the PHASE11
// self-tests.
// Welcome-screen input gate (the Welcome section before Run()
// owns the definition of the state; this flag is its frame-fresh
// verdict): true while the screen is up, on its dismiss frame,
// and through the swallow tail that follows (until the buttons
// that were down at the dismiss are back up — hard-capped at
// kWelcomeTailCapMs after the dismiss, whatever the pad reads).
// While it holds, the just-pressed helpers
// (CtrlJust, StopPadJust, StopHornJust) answer false and Run()'s
// menu branches are skipped, so the press that dismisses the
// screen is consumed by construction and cannot leak into any
// handler. CtrlDown deliberately stays truthful — the duration
// classifiers sample it, and their gates carry the welcome term
// themselves (see DlsTick / HeadlightTick).
#include "core_state.h"
// ---------- frontend control ids (PAD group 2 = FRONTEND_CONTROL) ---------
constexpr int32_t kCtrlDown = 187, kCtrlUp = 188, kCtrlLeft = 189,
                  kCtrlRight = 190, kCtrlAccept = 201, kCtrlCancel = 202,
                  kCtrlX = 203, kCtrlY = 204, kCtrlLb = 205, kCtrlRb = 206;
constexpr int32_t kCtrlPhone = 27, kCtrlCellphoneUp = 172,
                  kCtrlCellphoneDown = 173, kCtrlCellphoneLeft = 174,
                  kCtrlCellphoneRight = 175, kCtrlCellphoneSelect = 176,
                  kCtrlCellphoneCancel = 177,
                  kCtrlCellphoneScrollFwd = 180,
                  kCtrlCellphoneScrollBack = 181,
                  kCtrlCellphoneCameraExpression = 186;
// Gameplay (group 0) aliases of the four physical inputs the menu
// capture covers — both bumpers, the D-pad, A and B — resolved from
// the CONTROL_ACTION enum (dev_ng commands_pad.sch): the same
// physical button surfaces under a different action id in each
// gameplay context (on foot, in a vehicle, on a pushbike,
// parachuting, inside the phone UI), and every alias has to be
// disabled or the ones left out still reach the game while the
// menu is open (see MenuCaptureInput).
constexpr int32_t kCtrlCharacterWheel = 19,  // INPUT_CHARACTER_WHEEL (D-pad Down, hold)
                  kCtrlMultiplayerInfo = 20, // INPUT_MULTIPLAYER_INFO (D-pad Down)
                  kCtrlSprint = 21,          // INPUT_SPRINT (A)
                  kCtrlJump = 22,            // INPUT_JUMP (A family)
                  kCtrlEnter = 23,           // INPUT_ENTER (A family)
                  kCtrlSelectWeapon = 37,    // INPUT_SELECT_WEAPON (LB, weapon wheel)
                  kCtrlCover = 44,           // INPUT_COVER (RB)
                  kCtrlReload = 45,          // INPUT_RELOAD (B)
                  kCtrlTalk = 46,            // INPUT_TALK (D-pad Right)
                  kCtrlDetonate = 47;        // INPUT_DETONATE (D-pad Left)
constexpr int32_t kCtrlContext = 51;         // INPUT_CONTEXT (the context-
                  // intention button: the taxi hail's press, taxiLauncher.sc's
                  // "Press ~INPUT_CONTEXT~ to hail a Taxi" TXM_H01 intention;
                  // id counted in the game's control_mapping.psc from the
                  // INPUT_TALK=46 anchor this table already carries)
constexpr int32_t kCtrlThrowGrenade = 58,    // INPUT_THROW_GRENADE (LB tap)
                  kCtrlVehAim = 68,          // INPUT_VEH_AIM (LB, drive-by)
                  kCtrlVehAttack = 69,       // INPUT_VEH_ATTACK (RB, drive-by)
                  kCtrlVehHandbrake = 76,    // INPUT_VEH_HANDBRAKE (RB)
                  kCtrlVehHotwireLeft = 77,  // INPUT_VEH_HOTWIRE_LEFT (D-pad Left)
                  kCtrlVehHotwireRight = 78, // INPUT_VEH_HOTWIRE_RIGHT (D-pad Right)
                  kCtrlVehCinCam = 80,       // INPUT_VEH_CIN_CAM (B, hold)
                  kCtrlVehNextRadio = 81,    // INPUT_VEH_NEXT_RADIO (D-pad Right)
                  kCtrlVehPrevRadio = 82,    // INPUT_VEH_PREV_RADIO (D-pad Left)
                  kCtrlVehNextRadioTrack = 83, // INPUT_VEH_NEXT_RADIO_TRACK (D-pad Right)
                  kCtrlVehPrevRadioTrack = 84; // INPUT_VEH_PREV_RADIO_TRACK (D-pad Left)
constexpr int32_t kCtrlVehHeadlight = 74; // INPUT_VEH_HEADLIGHT (D-pad Right,
// in a vehicle) — plugin-owned while driving (headlight control,
// see HeadlightTick) and part of the menu capture while a menu is
// open, so D-pad Right never reaches the game under either.
// Welcome-screen census extras (the dismiss scan in the Welcome
// section): values counted off dev_ng's CONTROL_ACTION enum
// (commands_pad.sch) and validated against every id above — all
// 33 anchors reproduce.
constexpr int32_t kCtrlFrontendPause = 199, // INPUT_FRONTEND_PAUSE (+)
                  kCtrlFrontendPauseAlt = 200, // INPUT_FRONTEND_PAUSE_ALTERNATE (-)
                  kCtrlVehLookBehind = 79, // INPUT_VEH_LOOK_BEHIND (R3, in a vehicle)
                  kCtrlDuck = 36,   // INPUT_DUCK (left-stick click family)
                  kCtrlVehExit = 75; // INPUT_VEH_EXIT (Y, in a vehicle)
constexpr int32_t kCtrlVehFlyYawLeft = 89,   // INPUT_VEH_FLY_YAW_LEFT (LB)
                  kCtrlVehFlyYawRight = 90,  // INPUT_VEH_FLY_YAW_RIGHT (RB)
                  kCtrlPushbikePedal = 136,  // INPUT_VEH_PUSHBIKE_PEDAL (A)
                  kCtrlPushbikeSprint = 137, // INPUT_VEH_PUSHBIKE_SPRINT (A)
                  kCtrlMeleeLight = 140,     // INPUT_MELEE_ATTACK_LIGHT (B)
                  kCtrlMeleeHeavy = 141,     // INPUT_MELEE_ATTACK_HEAVY (B)
                  kCtrlMeleeAlternate = 142, // INPUT_MELEE_ATTACK_ALTERNATE (B)
                  // The SAME two attacks under their legacy enum
                  // names: dev_ng commands_pad.sch carries
                  // INPUT_MELEE_ATTACK1 = 263 / INPUT_MELEE_ATTACK2
                  // = 264 with the header's own note "This has been
                  // renamed to INPUT_MELEE_ATTACK_LIGHT / _HEAVY".
                  // Which alias the port's pad map binds is not
                  // decidable from the headers, so the section 25
                  // combo-arm suppression disables BOTH sets —
                  // disabling an unbound id is a no-op.
                  kCtrlMeleeAttack1 = 263,   // INPUT_MELEE_ATTACK1 (= LIGHT)
                  kCtrlMeleeAttack2 = 264,   // INPUT_MELEE_ATTACK2 (= HEAVY)
                  kCtrlParachuteDeploy = 144,   // INPUT_PARACHUTE_DEPLOY (A)
                  kCtrlParachuteBrakeLeft = 152,  // INPUT_PARACHUTE_BRAKE_LEFT (LB)
                  kCtrlParachuteBrakeRight = 153; // INPUT_PARACHUTE_BRAKE_RIGHT (RB)

constexpr int32_t kStationBlipDisplay = 4;  // BLIP_DISPLAY DISPLAY_BOTH
constexpr int32_t kCpModeNone = 0, kCpModeFollow = 1, kCpModeMimic = 2,
                  kCpModeMarker = 3;
constexpr uint32_t kRelGroupCop = 0x84DCFA42u;    // "COP"
constexpr int32_t kFollowFootFlags = 3;   // 1 | 2
constexpr float kDispatchBoxBottom = 0.940f;
constexpr int32_t kLightsForceOff = 1;    // VEHICLE_LIGHT_SETTING
constexpr int32_t kCtrlLookBehind = 26; // INPUT_LOOK_BEHIND (R3
constexpr int32_t kHlLogLineCap = 112;
constexpr uint32_t kRelGroupPlayer = 0x6F0783F5u; // "PLAYER"
constexpr uint32_t kStoreTagCiv = 0x4C585032u;      // LXP2
inline constexpr const char* kStpQuestionNames[3] = {"Licence", "Destination",
                                              "Drinking"};
// The recording family (dev_ng commands_pad.sch, CONTROL_ACTION
// enum counted off INPUT_NEXT_CAMERA = 0; the count reproduces
// every anchor above — FRONTEND_DOWN 187, UP 188, ACCEPT 201,
// PHONE 27, VEH_HEADLIGHT 74, FRONTEND_LB 205). The game's
// replay help pair ("A Start Recording" / "Y Turn On Action
// Replay", posted under the minimap) is driven by these
// controls: on this pad the secondary start/stop control reads
// held while D-pad Down is held, so holding Down to scroll a
// menu surfaced the prompt with no menu input involved (his
// photo, 2026-10-19 22:12). The original build's own menu
// capture disabled exactly 288 / 289 / 302 against the same
// leak (lspdnx/globals.sc, LSPDNX_MENU_CAPTURE_INPUT); the
// rewrite's capture never carried them. The whole family is
// captured (see CaptureReplayControls): every remaining id is
// a Rockstar Editor control with no meaning outside the
// editor, and disabling an unbound id is a no-op.
constexpr int32_t kCtrlSaveReplayClip = 170, // INPUT_SAVE_REPLAY_CLIP
                  kCtrlReplayStartStop = 288, // INPUT_REPLAY_START_STOP_RECORDING
                  kCtrlReplayStartStop2 = 289, // INPUT_REPLAY_START_STOP_RECORDING_SECONDARY
                  kCtrlReplayBlockFirst = 296, // INPUT_REPLAY_MARKER_DELETE …
                  kCtrlReplayBlockLast = 328, // … INPUT_REPLAY_PREVIEW_AUDIO (one contiguous block; 302 INPUT_REPLAY_RECORD rides inside it)
                  kCtrlReplaySnapmatic = 349; // INPUT_REPLAY_SNAPMATIC_PHOTO
// The weapon wheel family (same enum count, same anchors).
// INPUT_SELECT_WEAPON (kCtrlSelectWeapon = 37, declared with
// the gameplay aliases below) is the wheel's open action: on
// this pad a bumper HOLD surfaces through it — both bumpers
// (his reports, 2026-10-19 22:25/22:26). The placement
// captures already disable the frontend bumper ids (205/206)
// and the wheel still opened on a hold, which convicts this
// separate action: the game's wheel logic reads 37, not the
// frontend ids. The remaining four are wheel-internal — the
// stick axes the open wheel navigates with (12/13) and the
// cycle actions (14/15) — meaningless while the wheel never
// opens, disabled alongside on the recording family's floor
// logic. INPUT_SELECT_WEAPON_* (157-165) stay OUT: those are
// direct category selects, a different feature, and the menu
// capture leaves them alone too. Captured in placement ONLY
// (see CaptureWeaponWheelControls): the wheel is legitimate
// everywhere else.
constexpr int32_t kCtrlWeaponWheelUd = 12,   // INPUT_WEAPON_WHEEL_UD
                  kCtrlWeaponWheelLr = 13,   // INPUT_WEAPON_WHEEL_LR
                  kCtrlWeaponWheelNext = 14, // INPUT_WEAPON_WHEEL_NEXT
                  kCtrlWeaponWheelPrev = 15; // INPUT_WEAPON_WHEEL_PREV
constexpr float kPedRange = 3.0f; // officer <-> driver, metres

// core helpers defined in core.cpp (was main.cpp front section)
Vector3 MakeVec(float x, float y, float z);
float Dist3Sq(const Vector3& p, float x, float y, float z);
int RoundToInt(float v);
bool CtrlDown(int32_t ctrl);
bool CtrlJust(int32_t ctrl);
void LogCat(char* buf, int& len, int cap, const char* s);
void LogNum(char* buf, int& len, int cap, int32_t v);
void LogHex32(char* buf, int& len, int cap, uint32_t v);
// prompt-hold predicates defined with their owning sections
bool ChkPromptHolds();



// ---------- shared declarations (split: moved verbatim) ----------
constexpr int32_t kSnapComps = 12;   // ped components 0..11

constexpr int32_t kSnapProps = 8;    // prop anchors 0..7

constexpr int32_t kSnapWords = 128;  // serialized size (see layout below)

struct CivSnapshot {
    bool valid = false;
    uint32_t model = 0;
    int32_t health = 0, armour = 0, maxHealth = 0;
    int32_t comp[kSnapComps][3]{}; // drawable, texture, palette
    int32_t prop[kSnapProps][2]{}; // drawable (-1 = none), texture
    uint32_t weaponHash[kSnapWeapons]{};
    int32_t weaponAmmo[kSnapWeapons]{};
    int32_t weaponCount = 0;
    // EUP Stage 2 face pairing token (2026-10-20): the token
    // of the FaceStore (LXP15) record captured alongside this
    // snapshot; 0 = no face paired (every pre-Stage-2 record).
    uint32_t faceToken = 0;
};

constexpr uint32_t kStoreTagFace = 0x4C585046u;     // LXP15

struct FaceStore {
    ScriptHook::Util::SavedSettings<48> store;
    uint32_t token = 0;
    bool present = false;
    int32_t blend[6]{};
    float blendMix[3]{};
    bool isParent = false;
    int32_t eyeColour = 0;
    int32_t overlay[13]{};
    FaceStore() : store(kStoreTagFace, 1, "face-a.bin", "face-b.bin") {}
    void PackWords(uint32_t (&w)[48]) const {
        for (int i = 0; i < 48; ++i) w[i] = 0;
        w[0] = token;
        w[1] = present ? 1u : 0u;
        for (int i = 0; i < 6; ++i) w[2 + i] = uint32_t(blend[i]);
        for (int i = 0; i < 3; ++i) w[8 + i] = FloatBits(blendMix[i]);
        w[11] = isParent ? 1u : 0u;
        w[12] = uint32_t(eyeColour);
        for (int i = 0; i < 13; ++i) w[13 + i] = uint32_t(overlay[i]);
    }
    void ParseWords(const uint32_t (&w)[48]) {
        token = w[0];
        present = w[1] != 0;
        for (int i = 0; i < 6; ++i) blend[i] = int32_t(w[2 + i]);
        for (int i = 0; i < 3; ++i) blendMix[i] = BitsFloat(w[8 + i]);
        isParent = w[11] != 0;
        eyeColour = int32_t(w[12]);
        for (int i = 0; i < 13; ++i) overlay[i] = int32_t(w[13 + i]);
    }
    void Load() {
        uint32_t w[48]{};
        if (!store.Load(w)) return;
        ParseWords(w);
    }
    bool Save() {
        uint32_t w[48]{};
        PackWords(w);
        return store.Save(w);
    }
    void Invalidate() {
        token = 0;
        present = false;
        for (int i = 0; i < 6; ++i) blend[i] = 0;
        for (int i = 0; i < 3; ++i) blendMix[i] = 0.0f;
        isParent = false;
        eyeColour = 0;
        for (int i = 0; i < 13; ++i) overlay[i] = 0;
        const uint32_t w[48]{};
        // Same retry-once discipline as CivStore::Invalidate
        // (AUDIT-H H-02): a second failure is counted into
        // the same stations.txt line family (the shared
        // g_civInvalidateFailures counter SaveStationLog
        // prints) — the restore that called this has already
        // completed in memory, so the failure is reported,
        // never propagated.
        if (store.Save(w)) return;
        if (store.Save(w)) return;
        ++g_civInvalidateFailures;
        g_stationLogDirty = true;
    }
};

struct CpStore {
    ScriptHook::Util::SavedSettings<8> store;
    int32_t followDistIdx;
    int32_t followStyle;
    int32_t mimicSide;
    int32_t reposition;
    bool hadRecord;
    CpStore()
        : store(kStoreTagCp, 1, "cp-a.bin", "cp-b.bin"), followDistIdx(1),
          followStyle(1), mimicSide(0), reposition(0), hadRecord(false) {}
    void Load() {
        uint32_t w[8]{};
        if (!store.Load(w)) return;
        hadRecord = true;
        if (w[0] <= 2) followDistIdx = int32_t(w[0]);
        if (w[1] <= 2) followStyle = int32_t(w[1]);
        if (w[2] <= 1) mimicSide = int32_t(w[2]);
        if (w[3] <= 1) reposition = int32_t(w[3]);
    }
    void Save() {
        uint32_t w[8]{};
        w[0] = uint32_t(followDistIdx);
        w[1] = uint32_t(followStyle);
        w[2] = uint32_t(mimicSide);
        w[3] = uint32_t(reposition);
        (void)store.Save(w);
    }
    void SetDist(int32_t v) {
        if (v == followDistIdx) return;
        followDistIdx = v;
        Save();
    }
    void SetStyle(int32_t v) {
        if (v == followStyle) return;
        followStyle = v;
        Save();
    }
    void SetSide(int32_t v) {
        if (v == mimicSide) return;
        mimicSide = v;
        Save();
    }
    void SetRepos(int32_t v) {
        if (v == reposition) return;
        reposition = v;
        Save();
    }
};

constexpr int32_t kParkedOutfitEntryCount = 144;

struct OutfitStore {
    ScriptHook::Util::SavedSettings<256> store;
    struct Pick {
        int32_t entry = -1;
        int32_t togSlot[12];
        int32_t togDrawable[12];
        int32_t togTexture[12];
        Pick() {
            for (int32_t i = 0; i < 12; ++i) togSlot[i] = -1;
        }
    };
    Pick picks[16];
    OutfitStore() : store(kStoreTagOutfit, 1, "outfit-a.bin", "outfit-b.bin") {}
    void Load() {
        uint32_t w[256]{};
        if (!store.Load(w)) return;
        for (int32_t a = 0; a < 16; ++a) {
            const uint32_t* r = &w[a * 16];
            const int32_t entry = int32_t(r[0]) - 1;
            picks[a].entry =
                (entry >= -1 && entry < kParkedOutfitEntryCount)
                    ? entry
                    : -1;
            for (int32_t i = 0; i < 12; ++i) {
                const uint32_t v = r[1 + i];
                if (v == 0xFFFFFFFFu || (v >> 24) != 0) continue;
                picks[a].togSlot[i] = int32_t((v >> 16) & 0xFFu);
                picks[a].togDrawable[i] = int32_t((v >> 8) & 0xFFu);
                picks[a].togTexture[i] = int32_t(v & 0xFFu);
            }
        }
    }
    void Save() {
        uint32_t w[256]{};
        for (int32_t a = 0; a < 16; ++a) {
            uint32_t* r = &w[a * 16];
            r[0] = uint32_t(picks[a].entry + 1);
            for (int32_t i = 0; i < 12; ++i) {
                const int32_t enc = picks[a].togSlot[i];
                if (enc < 0 || picks[a].togDrawable[i] < 0 ||
                    picks[a].togDrawable[i] > 255 ||
                    picks[a].togTexture[i] < 0 ||
                    picks[a].togTexture[i] > 255) {
                    r[1 + i] = 0xFFFFFFFFu;
                    continue;
                }
                r[1 + i] = (uint32_t(enc) << 16) |
                           (uint32_t(picks[a].togDrawable[i]) << 8) |
                           uint32_t(picks[a].togTexture[i]);
            }
        }
        (void)store.Save(w);
    }
    // A new entry pick clears the agency's toggles: they were
    // dialled in against the old entry's family set, and carrying
    // them across families would dress slots the player never set
    // on this outfit.
    void SetEntry(int32_t agency, int32_t entry) {
        Pick& p = picks[agency];
        if (p.entry == entry) return;
        p.entry = entry;
        for (int32_t i = 0; i < 12; ++i) p.togSlot[i] = -1;
        Save();
    }
    // One toggle override; isDefault removes the record (the slot
    // falls back to the entry's own value).
    void SetToggle(int32_t agency, int32_t kind, int32_t slot,
                   int32_t drawable, int32_t texture, bool isDefault) {
        Pick& p = picks[agency];
        const int32_t enc = kind * 32 + slot;
        int32_t freeSlot = -1;
        for (int32_t i = 0; i < 12; ++i) {
            if (p.togSlot[i] == enc) {
                if (isDefault) {
                    p.togSlot[i] = -1;
                    Save();
                } else if (p.togDrawable[i] != drawable ||
                           p.togTexture[i] != texture) {
                    p.togDrawable[i] = drawable;
                    p.togTexture[i] = texture;
                    Save();
                }
                return;
            }
            if (p.togSlot[i] < 0 && freeSlot < 0) freeSlot = i;
        }
        if (isDefault || freeSlot < 0) return;
        p.togSlot[freeSlot] = enc;
        p.togDrawable[freeSlot] = drawable;
        p.togTexture[freeSlot] = texture;
        Save();
    }
};

struct LastDutyStore {
    ScriptHook::Util::SavedSettings<16> store;
    bool present = false;
    int32_t uniform = -1;
    int32_t v[kCharSlotCount] = {0, 0, 0, 0, 0, 0, -1};
    bool touched = false;
    LastDutyStore()
        : store(kStoreTagLastDuty, 1, "lastduty-a.bin", "lastduty-b.bin") {}
    void Load() {
        uint32_t w[16]{};
        if (!store.Load(w)) return;
        if (w[0] > 1 || w[1] > uint32_t(kUniformCount) || w[9] > 1)
            return;
        for (int32_t s = 0; s < kCharSlotCount; ++s)
            if (w[2 + s] > 512) return; // v + 1; counts are small
        present = w[0] != 0;
        uniform = int32_t(w[1]) - 1;
        for (int32_t s = 0; s < kCharSlotCount; ++s)
            v[s] = int32_t(w[2 + s]) - 1;
        touched = w[9] != 0;
    }
    void Save() {
        uint32_t w[16]{};
        w[0] = present ? 1u : 0u;
        w[1] = uint32_t(uniform + 1);
        for (int32_t s = 0; s < kCharSlotCount; ++s)
            w[2 + s] = uint32_t(v[s] + 1);
        w[9] = touched ? 1u : 0u;
        (void)store.Save(w);
    }
};






constexpr int32_t kMenuMaxDisplayRows = 18;















constexpr int kSigLights = 20;

// (the private DLS backend header dls_mem.h is NOT included here:
//  its consumers - core.cpp, dls.cpp, dls_mem.cpp, duty.cpp,
//  selftest.cpp - include it directly. Phase 2 step 8.)




// ---------- shared declarations (split: moved verbatim) ----------
#include "traffic_manager.h"









#include "tools.h"
struct ToolsStore {
    ScriptHook::Util::SavedSettings<8> store;
    // Defaults (his order, 2026-11-16): Speed Radar and ALPR
    // start OFF — these initializers are the no-record state;
    // a saved record still loads over them verbatim in Load().
    int32_t radarOn = 0, alprOn = 0;
    int32_t radarThresh = 70, radarUnits = 0;
    int32_t radarRadius = 70; // metres; radar range + ALPR envelope
    // The DLS master switch (2026-11-01, his spec): OFF is the
    // marked state (word 6), so a record written before the
    // field existed — word 6 zero, as ToolsPack always wrote
    // it — and a store with no record at all both mean DLS On,
    // the default. 0 = DLS enabled, 1 = DLS off (stock siren).
    int32_t dlsOff = 0;
    // The Speedgun switch (VST-14, prep 4): word 7, the last
    // spare word — zero in every record written before the
    // field existed decodes as Off (0 = gun off, 1 = gun on).
    // The gun and the radar are never on together: the Tools
    // rows keep that invariant (they share the sweep state
    // and the readout slot).
    int32_t speedgunOn = 0;
    bool hadRecord = false;
    ToolsStore()
        : store(kStoreTagTools, 1, "tools-a.bin", "tools-b.bin") {}
    void Load() {
        uint32_t w[8];
        if (!store.Load(w)) return;
        int32_t v[8];
        ToolsUnpack(w, v);
        radarOn = v[0];
        alprOn = v[1];
        // v[2] (the retired Radar Mode word) is unpacked but
        // never consulted: the radar is always Auto (2026-11-16).
        radarThresh = v[3];
        radarUnits = v[4];
        radarRadius = v[5];
        dlsOff = v[6];
        speedgunOn = v[7];
        hadRecord = true;
    }
    void Save() {
        // Word 2 keeps its slot (the layout never moves) and is
        // written 0 = Auto: the Radar Mode option is gone.
        const int32_t v[8] = {radarOn, alprOn, 0, radarThresh,
                              radarUnits, radarRadius, dlsOff,
                              speedgunOn};
        uint32_t w[8];
        ToolsPack(v, w);
        store.Save(w);
    }
};







struct PersonsStore {
    // RECCAP (2026-11-16): the store is one logical array of
    // kRecPersonWords words carried by kRecStoreChunks
    // journaled SavedSettings<256> chunk records — chunk i
    // holds words [i*256, i*256+256), tag base + i, schema 2,
    // files persons<i>-a.bin / persons<i>-b.bin. The seal
    // (layout marker + payload CRC + play clock) rides in the
    // LAST chunk and Save writes the chunks in ascending
    // order, so the seal lands last: a save torn by a crash
    // leaves a stale seal over a mixed payload, Unpack
    // refuses the assembly whole, and the store restarts
    // empty rather than misread. Load likewise requires
    // every chunk — one missing or invalid chunk refuses the
    // whole store. The pre-RECCAP single-record store (LXP7,
    // persons-a/b.bin, schema 1) is never opened.
    ScriptHook::Util::SavedSettings<256> chunks[kRecStoreChunks];
    PersonsStore()
        : chunks{
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 0, 2, "persons0-a.bin",
                  "persons0-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 1, 2, "persons1-a.bin",
                  "persons1-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 2, 2, "persons2-a.bin",
                  "persons2-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 3, 2, "persons3-a.bin",
                  "persons3-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 4, 2, "persons4-a.bin",
                  "persons4-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 5, 2, "persons5-a.bin",
                  "persons5-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 6, 2, "persons6-a.bin",
                  "persons6-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 7, 2, "persons7-a.bin",
                  "persons7-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagPersonsBase + 8, 2, "persons8-a.bin",
                  "persons8-b.bin")} {}
    void Load() {
        uint32_t slice[256]{};
        for (int32_t c = 0; c < kRecStoreChunks; ++c) {
            if (!chunks[c].Load(slice)) return;
            for (int32_t i = 0; i < 256; ++i)
                g_recStoreWords[c * 256 + i] = slice[i];
        }
        RecPersonsUnpack(g_recStoreWords, g_recPersons,
                         kRecPersonCap);
        for (const auto& r : g_recPersons)
            if (r.used && r.touch > g_recTouchClock)
                g_recTouchClock = r.touch;
    }
    void Save() {
        int32_t m = 0;
        for (const auto& r : g_recPersons)
            if (r.used) g_recPackTmp[m++] = r;
        RecPersonsPack(g_recPackTmp, m, g_recStoreWords);
        uint32_t slice[256]{};
        for (int32_t c = 0; c < kRecStoreChunks; ++c) {
            for (int32_t i = 0; i < 256; ++i)
                slice[i] = g_recStoreWords[c * 256 + i];
            chunks[c].Save(slice);
        }
    }
};

struct DocketStore {
    // RECCAP (2026-11-16): the persons store's chunk chain,
    // mirrored — one logical array of kRecCaseWords words
    // over journaled chunk records, tag
    // kStoreTagDocketBase + i, schema 2, files
    // docket<i>-a.bin / docket<i>-b.bin; the seal rides in
    // the last chunk and lands last on Save. The pre-RECCAP
    // single-record store (LXP8, docket-a/b.bin, schema 1)
    // is never opened.
    // CFIX-SCHED (2026-11-16): the chain is 11 chunks now
    // (kRecCaseChunks — the 6-word case record outgrew 9),
    // with its own assembly buffer (g_recCaseStoreWords).
    ScriptHook::Util::SavedSettings<256> chunks[kRecCaseChunks];
    DocketStore()
        : chunks{
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 0, 2, "docket0-a.bin",
                  "docket0-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 1, 2, "docket1-a.bin",
                  "docket1-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 2, 2, "docket2-a.bin",
                  "docket2-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 3, 2, "docket3-a.bin",
                  "docket3-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 4, 2, "docket4-a.bin",
                  "docket4-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 5, 2, "docket5-a.bin",
                  "docket5-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 6, 2, "docket6-a.bin",
                  "docket6-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 7, 2, "docket7-a.bin",
                  "docket7-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 8, 2, "docket8-a.bin",
                  "docket8-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 9, 2, "docket9-a.bin",
                  "docket9-b.bin"),
              ScriptHook::Util::SavedSettings<256>(
                  kStoreTagDocketBase + 10, 2, "docket10-a.bin",
                  "docket10-b.bin")} {}
    void Load() {
        uint32_t slice[256]{};
        for (int32_t c = 0; c < kRecCaseChunks; ++c) {
            if (!chunks[c].Load(slice)) return;
            for (int32_t i = 0; i < 256; ++i)
                g_recCaseStoreWords[c * 256 + i] = slice[i];
        }
        RecCasesUnpack(g_recCaseStoreWords, g_recCases,
                       kRecCaseCap);
    }
    void Save() {
        int32_t m = 0;
        for (const auto& c : g_recCases)
            if (c.used) g_recCaseTmp[m++] = c;
        RecCasesPack(g_recCaseTmp, m, g_recCaseStoreWords);
        uint32_t slice[256]{};
        for (int32_t c = 0; c < kRecCaseChunks; ++c) {
            for (int32_t i = 0; i < 256; ++i)
                slice[i] = g_recCaseStoreWords[c * 256 + i];
            chunks[c].Save(slice);
        }
    }
};



struct StationBlipNatives {
    bool probed = false;
    bool add = false;
    bool exists = false;
    bool sprite = false;
    bool getSprite = false;
    bool colour = false;
    bool display = false;
    bool shortRange = false;
    bool name = false;
};

struct Phase2Natives {
    bool probed = false;
    bool setExtra = false, extraOn = false, extraExists = false;
    bool setSiren = false, setInd = false, lightsState = false;
    bool setLights = false, setFullbeam = false; // headlight control
    bool vehIn = false, seatPed = false, inAnyVeh = false;
    bool inVeh = false; // IS_PED_IN_VEHICLE (a named vehicle)
    bool createVeh = false, groundVeh = false, delVeh = false,
         mission = false, plate = false;
    bool freezePos = false, engineOn = false, doorsLocked = false;
    bool warpPed = false, muteSirens = false, cutscene = false;
    bool actAsIfSiren = false;
    bool sirenState = false, sirenAudio = false;
    bool setCoords = false, groundZ = false, modelDims = false;
    bool nearVeh = false, nearPed = false, nearObj = false;
};

#include "backup_pursuit.h"



struct TmStore {
    ScriptHook::Util::SavedSettings<8> store;
    TmStore() : store(kStoreTagTm, 1, "tm-a.bin", "tm-b.bin") {}
    void Load() {
        uint32_t w[8]{};
        if (!store.Load(w)) return;
        g_tm.repeat = w[0] != 0;
        g_tm.groundSnap = w[1] != 0;
        g_tm.zonesOn = w[2] != 0;
        g_tm.brakingOn = w[3] != 0;
        if (w[4] < uint32_t(kTmSceneSlots))
            g_tm.sceneSlot = int32_t(w[4]);
        // Stored selectors are one-based; validate unsigned words before
        // converting, so malformed high-bit values cannot wrap through.
        if (w[5] >= 1u && w[5] <= uint32_t(kTmCatalogCount))
            g_tm.selCat = int32_t(w[5] - 1u);
        if (w[6] >= 1u && w[6] <= uint32_t(kDuiTemplateCount))
            g_tm.chkLayout = int32_t(w[6] - 1u);
    }
    void Save() {
        uint32_t w[8]{};
        w[0] = g_tm.repeat ? 1u : 0u;
        w[1] = g_tm.groundSnap ? 1u : 0u;
        w[2] = g_tm.zonesOn ? 1u : 0u;
        w[3] = g_tm.brakingOn ? 1u : 0u;
        w[4] = uint32_t(g_tm.sceneSlot);
        w[5] = uint32_t(g_tm.selCat + 1);
        w[6] = uint32_t(g_tm.chkLayout + 1);
        (void)store.Save(w);
    }
};





#include "callouts.h"


struct CalloutStore {
    ScriptHook::Util::SavedSettings<8> store;
    CalloutStore()
        : store(kStoreTagCallouts, 1, "callouts-a.bin", "callouts-b.bin") {}
    void Load() {
        uint32_t w[8];
        if (!store.Load(w)) return;
        CalloutStoreData d;
        if (CalloutUnpack(w, 8, d)) {
            loaded = d;
            hasLoaded = true;
        }
    }
    void Save() {
        uint32_t w[8];
        int32_t n = 0;
        CalloutPack(data, w, n);
        store.Save(w);
    }
    CalloutStoreData data;   // persisted mirror (Save source)
    CalloutStoreData loaded; // boot read (adopted once)
    bool hasLoaded = false;
};
















constexpr int32_t kCoArchA1 = 1; // talk & resolve
constexpr int32_t kCoArchA2 = 2; // armed threat
constexpr int32_t kCoArchA3 = 3; // scene secure (body / evidence)
constexpr int32_t kCoArchA4 = 4; // vehicle incident
constexpr int32_t kCoArchA5 = 5; // traffic duty
constexpr int32_t kCoArchA6 = 6; // warrant / suspicious
constexpr int32_t kCoArchA7 = 7; // robbery in progress
constexpr int32_t kCoArchA8 = 8; // false alarm

// Descriptor flags.
constexpr uint32_t kCoFlagA8Roll = 1;    // may convert to a false
                                         // alarm at spawn (15%)
constexpr uint32_t kCoFlagAlarmRoll = 2; // A7 robbery / A8 dry
                                         // roll 50/50 at spawn
constexpr uint32_t kCoFlagBankRoll = 4;  // A1 clerk assist / A7
                                         // bank robbery 50/50
constexpr uint32_t kCoFlagMvaTable = 8;  // spot from the MVA
                                         // point tables
constexpr uint32_t kCoFlagFleeRoll = 16; // MVA INI flee-on-sight
                                         // roll (35%)


// Single-definition: kCalloutDescs is inline (one copy) - docs/TABLES.md.
// The Tier 1 launch list + Tier 1.5, EXACT per the prep (deduped
// across the six source packs; see docs/CALLOUT-ROSTER.md).
// Tier 2 skins (tier field 3) joined with the Pursuit build and
// Tier 3 skins (tier field 4) with the Backup build — the tier
// field is the MANAGER's tier slot minus one for the pursuit
// family (see CalloutMgrPass). Tier 4 (choreography) is NOT
// here, and UnitedCallouts' Aliens is excluded by his call
// (unmade).
inline constexpr CalloutDesc kCalloutDescs[] = {
    // --- A1 talk & resolve -------------------------------------
    {"Welfare Check", 1, kCoArchA1, 3, 2, 0, 10, 0, 0, -1, -1},
    {"Noise Disturbance", 1, kCoArchA1, 0, 2, 0, 10, 0, 0, 18, 2},
    {"Noise Disturbance - Band", 1, kCoArchA1, 0, 2, 1, 6, 0, 0, 18, 2},
    {"Parking Dispute", 1, kCoArchA1, 1, 2, 0, 8, 0, 0, -1, -1},
    {"Drunk Person Causing Disturbance", 1, kCoArchA1, 4, 2, 0, 9, 0, 0, -1, -1},
    {"Public Urination", 1, kCoArchA1, 0, 2, 0, 7, 0, 0, -1, -1},
    {"Customer Refusing To Leave", 1, kCoArchA1, 1, 2, 0, 9, 0, 1, -1, -1},
    {"Trespassing", 1, kCoArchA1, 0, 2, 0, 9, 0, 0, -1, -1},
    {"Trespassing - Motel", 1, kCoArchA1, 1, 2, 0, 7, 0, 0, -1, -1},
    {"Trespassing - Property", 1, kCoArchA1, 1, 2, 0, 7, 0, 0, -1, -1},
    {"Trespassing - Taxi Yard", 1, kCoArchA1, 1, 2, 1, 5, 0, 0, -1, -1},
    {"Neighbor Harassment", 1, kCoArchA1, 1, 2, 0, 7, 0, 0, -1, -1},
    {"Domestic Dispute", 1, kCoArchA1, 1, 3, 0, 8, 0, 0, -1, -1},
    {"Store Dispute", 1, kCoArchA1, 1, 2, 0, 8, 0, 1, -1, -1},
    {"Taxi Driver Dispute", 1, kCoArchA1, 1, 2, 0, 7, 0, 0, -1, -1},
    {"Delivery Driver Dispute", 1, kCoArchA1, 1, 2, 0, 6, 0, 0, -1, -1},
    {"Garbage Collection Dispute", 1, kCoArchA1, 1, 2, 0, 5, 0, 0, -1, -1},
    {"Blocked Driveway Dispute", 1, kCoArchA1, 2, 2, 0, 6, 0, 0, -1, -1},
    {"Fish Harassment", 1, kCoArchA1, 0, 2, 2, 6, 0, 0, -1, -1},
    {"Park Bench Sleeper", 2, kCoArchA1, 5, 2, 0, 6, 0, 0, 22, 6},
    {"Sergeant Requested", 2, kCoArchA1, 6, 2, 0, 5, 0, 0, -1, -1},
    {"Indecent Exposure", 2, kCoArchA1, 0, 2, 0, 5, 0, 0, -1, -1},
    // --- A2 armed threat ----------------------------------------
    {"Fight", 1, kCoArchA2, 3, 3, 0, 9, 0, 0, -1, -1},
    {"Bar Fight", 1, kCoArchA2, 4, 3, 0, 6, 0, 0, 18, 4},
    {"Person With Knife", 1, kCoArchA2, 0, 3, 0, 8, 0, 0, -1, -1},
    {"Knife Attack", 1, kCoArchA2, 0, 3, 0, 6, 0, 0, -1, -1},
    {"Open Carry", 1, kCoArchA2, 1, 2, 0, 7, 0, 0, -1, -1},
    {"Brandishing Weapon", 1, kCoArchA2, 1, 3, 0, 8, 0, 0, -1, -1},
    {"Shots Fired", 1, kCoArchA2, 2, 3, 0, 7, 0, 0, -1, -1},
    {"Public Peace Disturbance", 1, kCoArchA2, 5, 2, 0, 7, 0, 0, -1, -1},
    // --- A3 scene secure ----------------------------------------
    {"Dead Body Found", 1, kCoArchA3, 0, 2, 0, 8, 0, 0, -1, -1},
    {"Construction Worker Dead", 1, kCoArchA3, 1, 2, 0, 5, 0, 0, -1, -1},
    {"Unresponsive Driver", 1, kCoArchA3, 2, 2, 0, 5, 0, 0, -1, -1},
    {"Pool Accident", 2, kCoArchA3, 0, 2, 0, 4, 0, 0, 8, 20},
    // --- A4 vehicle incident ------------------------------------
    {"Motor Vehicle Accident", 1, kCoArchA4, 0, 2, 0, 10,
     kCoFlagMvaTable | kCoFlagFleeRoll, 0, -1, -1},
    {"Motor Vehicle Accident 2", 1, kCoArchA4, 1, 2, 0, 8,
     kCoFlagMvaTable, 0, -1, -1},
    {"Broken Down Vehicle", 1, kCoArchA4, 2, 2, 0, 8, 0, 0, -1, -1},
    {"Vehicle Stopped On Shoulder", 1, kCoArchA4, 3, 2, 0, 7, 0, 0, -1, -1},
    {"Vehicle Driving Without Lights", 1, kCoArchA4, 4, 2, 0, 6, 0, 0, 19, 6},
    {"Illegal Parking", 1, kCoArchA4, 5, 2, 0, 7, 0, 0, -1, -1},
    {"Car Accident", 1, kCoArchA4, 6, 2, 0, 8, 0, 0, -1, -1},
    {"Truck Crash", 1, kCoArchA4, 7, 2, 0, 5, 0, 0, -1, -1},
    {"Reckless Dirt Bike", 2, kCoArchA4, 8, 2, 0, 5, 0, 0, -1, -1},
    // --- A5 traffic duty ----------------------------------------
    {"Traffic Control After Crash", 1, kCoArchA5, 0, 2, 0, 7, 0, 0, -1, -1},
    {"Lane Closure", 1, kCoArchA5, 1, 2, 0, 6, 0, 0, -1, -1},
    {"Road Repair Assistance", 1, kCoArchA5, 2, 2, 0, 6, 0, 0, -1, -1},
    {"Speed Trap", 1, kCoArchA5, 3, 2, 0, 7, 0, 0, -1, -1},
    {"Blocking Traffic", 1, kCoArchA5, 4, 2, 0, 8, 0, 0, -1, -1},
    {"Vehicle Blocking Traffic", 1, kCoArchA5, 4, 2, 0, 6, 0, 0, -1, -1},
    // --- A6 warrant / suspicious --------------------------------
    {"Warrant For Arrest", 1, kCoArchA6, 0, 3, 0, 9, 0, 0, -1, -1},
    {"Outstanding Arrest Warrant", 1, kCoArchA6, 0, 3, 0, 8, 0, 0, -1, -1},
    {"Suspicious Person", 1, kCoArchA6, 1, 2, 0, 10, kCoFlagA8Roll, 0, -1, -1},
    {"Suspicious Vehicle", 1, kCoArchA6, 2, 2, 0, 8, kCoFlagA8Roll, 0, -1, -1},
    {"Suspicious Car", 1, kCoArchA6, 3, 2, 0, 7, kCoFlagA8Roll, 0, -1, -1},
    {"Suspicious Parked Car", 1, kCoArchA6, 3, 2, 0, 7, kCoFlagA8Roll, 0, -1, -1},
    {"Suspicious Activity Parking Garage", 1, kCoArchA6, 4, 2, 0, 6,
     kCoFlagA8Roll, 0, -1, -1},
    {"Suspicious ATM Activity", 1, kCoArchA6, 5, 2, 0, 6, kCoFlagA8Roll, 0, -1, -1},
    {"Poaching", 1, kCoArchA6, 6, 2, 2, 6, 0, 0, -1, -1},
    {"Citizens Arrest", 1, kCoArchA6, 7, 3, 0, 6, 0, 0, -1, -1},
    {"Supervisor Traffic Stop", 1, kCoArchA6, 8, 2, 0, 5, 0, 0, -1, -1},
    {"Suspicious Noise Behind Business", 2, kCoArchA6, 1, 2, 0, 6,
     kCoFlagA8Roll, 1, -1, -1},
    {"Vandalizing", 2, kCoArchA6, 1, 2, 0, 5, kCoFlagA8Roll, 0, -1, -1},
    {"Suspected Stalking", 2, kCoArchA6, 1, 2, 0, 5, kCoFlagA8Roll, 0, -1, -1},
    // --- A7 robbery in progress ---------------------------------
    {"Store Robbery In Progress", 1, kCoArchA7, 0, 3, 0, 7, 0, 1, -1, -1},
    {"Active ATM Robbery", 1, kCoArchA7, 1, 3, 0, 6, 0, 0, -1, -1},
    {"Silent Store Alarm", 1, kCoArchA7, 2, 2, 0, 6, kCoFlagAlarmRoll, 1, -1, -1},
    {"Bank Needs Assistance", 1, kCoArchA7, 3, 3, 0, 5, kCoFlagBankRoll, 2, -1, -1},
    // --- A8 false alarm ------------------------------------------
    {"Fake Call", 1, kCoArchA8, 0, 2, 0, 4, 0, 0, -1, -1},
    {"Toilet Paper Bandit", 2, kCoArchA6, 1, 2, 0, 3, 0, 0, -1, -1},
    // --- Tier 2 (PURSUIT.md; unlocked by the Pursuit build) -----
    // Chase skins on the existing builders: A6 carries the stolen
    // family + Manhunt + High Speed Pursuit (variants 9-17), A4
    // the moving-offence skins (variants 9-11), A2 the armored
    // gunman (variant 7). Their resolutions route into the
    // pursuit latch (CalloutChaseFlee / the HSP intercept stage);
    // tier 3 rides CalloutPickDesc with no gating change.
    {"Stolen Emergency Vehicle", 3, kCoArchA6, 9, 3, 0, 10, 0, 0, -1, -1},
    {"Stolen Cop Vehicle", 3, kCoArchA6, 10, 3, 0, 10, 0, 0, -1, -1},
    {"Stolen Bus Incident", 3, kCoArchA6, 11, 3, 0, 8, 0, 0, -1, -1},
    {"Stolen Bus", 3, kCoArchA6, 11, 3, 0, 8, 0, 0, -1, -1},
    {"Stolen Commercial Vehicle", 3, kCoArchA6, 12, 3, 0, 10, 0, 0, -1, -1},
    {"Stolen Dumptruck", 3, kCoArchA6, 13, 3, 0, 8, 0, 0, -1, -1},
    {"Stolen Tanker", 3, kCoArchA6, 14, 3, 0, 8, 0, 0, -1, -1},
    {"Money Truck Theft", 3, kCoArchA6, 15, 3, 0, 10, 0, 0, -1, -1},
    {"Manhunt", 3, kCoArchA6, 16, 3, 0, 10, 0, 0, -1, -1},
    {"High Speed Pursuit", 3, kCoArchA6, 17, 3, 0, 10, 0, 0, -1, -1},
    {"Hit and Run", 3, kCoArchA4, 9, 3, 0, 10, 0, 0, -1, -1},
    {"Aggressive Driver Reported", 3, kCoArchA4, 10, 3, 0, 10, 0, 0, -1, -1},
    {"Tractor Pursuit", 3, kCoArchA4, 11, 3, 2, 6, 0, 0, -1, -1},
    {"Heavily Armored Gunman", 3, kCoArchA2, 7, 3, 0, 8, 0, 0, -1, -1},
    // --- Tier 3 (Backup/services; tier field 4) ----------------
    // The locked roster's nine, unlocked by the shipped Backup
    // system: every skin dispatches a real Backup package to the
    // scene anchor on accept (BackupTier3Dispatch) and is built
    // on a NEW variant of a shipped archetype, so no shipped
    // variant's behaviour changes. A6 v18-v21 = the traffic-stop
    // backup family (the A6 v8 supervisor-stop tableau with a
    // backup package; v19's driver is wanted), v22 = K9 search;
    // A1 v7 = prison transport handover; A5 v5 = ambulance
    // escort; A3 v3 = injured officer; A2 v8 = officer shootout.
    {"Traffic Stop Backup", 4, kCoArchA6, 18, 2, 0, 6, 0, 0, -1, -1},
    {"Traffic Stop Backup 2", 4, kCoArchA6, 19, 3, 0, 5, 0, 0, -1, -1},
    {"Traffic Stop Backup 3", 4, kCoArchA6, 20, 3, 0, 5, 0, 0, -1, -1},
    {"Traffic Stop Backup Required", 4, kCoArchA6, 21, 3, 0, 4, 0, 0, -1, -1},
    {"K9 Backup Required", 4, kCoArchA6, 22, 3, 0, 5, 0, 0, -1, -1},
    {"Prison Transport", 4, kCoArchA1, 7, 2, 0, 5, 0, 0, -1, -1},
    {"Ambulance Escort", 4, kCoArchA5, 5, 2, 0, 5, 0, 0, -1, -1},
    {"Injured Cop", 4, kCoArchA3, 3, 3, 0, 5, 0, 0, -1, -1},
    {"Officer Shootout", 4, kCoArchA2, 8, 3, 0, 5, 0, 0, -1, -1},
    // --- Tier 4 (choreography; tier field 5) ------------------
    // Build 1 of prep D6: the Scene Director's TWO PILOT sheets
    // only (docs/CHOREOGRAPHY-PREP.md sections 5-7). The other
    // 48 Tier 4 names stay on the locked roster until their own
    // batches are ordered. The arch field is the sheet's
    // DEGRADE target; variant 90 is the choreography variant
    // (no shipped archetype builder reads it — the sheet's
    // staged cast comes from the ChoreoSheet, section 4.1).
    // Hostage Situation: grade 2 (the D7 census found its
    // held-hostage set, missprologueig_1). Drug Transaction:
    // its census came back empty for a synchronized exchange,
    // so per D7 it ships grade-1-only (twins promoted).
    {"Hostage Situation", 5, kCoArchA2, 90, 3, 0, 6, 0, 1, -1, -1, 0},
    {"Drug Transaction", 5, kCoArchA6, 90, 2, 0, 7, 0, 0, -1, -1, 1},
};
constexpr int32_t kCalloutDescCount =
    int32_t(sizeof(kCalloutDescs) / sizeof(kCalloutDescs[0]));


struct BackupStore {
    ScriptHook::Util::SavedSettings<4> store;
    BackupStore()
        : store(kStoreTagBackup, 1, "backup-a.bin", "backup-b.bin") {}
    void Load() {
        uint32_t w[4] = {};
        if (!store.Load(w)) return;
        BackupStoreData d;
        if (BackupUnpack(w, 4, d)) {
            loaded = d;
            hasLoaded = true;
        }
    }
    void Save() {
        uint32_t w[4] = {};
        int32_t n = 0;
        BackupPack(data, w, n);
        store.Save(w);
    }
    BackupStoreData data;
    BackupStoreData loaded;
    bool hasLoaded = false;
};


struct PursuitStore {
    ScriptHook::Util::SavedSettings<4> store;
    PursuitStore()
        : store(kStoreTagPursuit, 1, "pursuit-a.bin", "pursuit-b.bin") {}
    void Load() {
        uint32_t w[4] = {};
        if (!store.Load(w)) return;
        PursuitStatsData d;
        if (PursuitStatsUnpack(w, 4, d)) {
            loaded = d;
            hasLoaded = true;
        }
    }
    void Save() {
        uint32_t w[4] = {};
        int32_t n = 0;
        PursuitStatsPack(data, w, n);
        store.Save(w);
    }
    PursuitStatsData data;
    PursuitStatsData loaded;
    bool hasLoaded = false;
};





constexpr uint32_t kStoreTagDlsPick = 0x4C585033u;  // LXP3
constexpr int32_t kDlsStageDefault = 3;
struct DlsPickStore {
    ScriptHook::Util::SavedSettings<72> store;
    DlsPickStore()
        : store(kStoreTagDlsPick, 1, "dlspick-a.bin", "dlspick-b.bin") {}
    struct Entry {
        uint32_t model = 0;
        int32_t sel = 0;
    };
    Entry entries[32];
    int32_t count = 0;
    void Load() {
        uint32_t w[72]{};
        if (!store.Load(w)) return;
        int32_t n = int32_t(w[0]);
        if (n < 0) n = 0;
        if (n > 32) n = 32;
        count = 0;
        for (int32_t i = 0; i < n; ++i) {
            const uint32_t m = w[1 + i * 2];
            const int32_t s = int32_t(w[2 + i * 2]);
            if (m && s >= 1 && s <= 22) {
                entries[count].model = m;
                entries[count].sel = s;
                ++count;
            }
        }
    }
    void Save() {
        uint32_t w[72]{};
        w[0] = uint32_t(count);
        for (int32_t i = 0; i < count; ++i) {
            w[1 + i * 2] = entries[i].model;
            w[2 + i * 2] = uint32_t(entries[i].sel);
        }
        (void)store.Save(w);
    }
    int32_t Get(uint32_t model) const {
        for (int32_t i = 0; i < count; ++i)
            if (entries[i].model == model) return entries[i].sel;
        return 0;
    }
    void Set(uint32_t model, int32_t sel) {
        for (int32_t i = 0; i < count; ++i) {
            if (entries[i].model != model) continue;
            if (entries[i].sel == sel) return;
            entries[i].sel = sel;
            Save();
            return;
        }
        if (count >= 32) return; // full: the pick does not persist
        entries[count].model = model;
        entries[count].sel = sel;
        ++count;
        Save();
    }
};




void ParseSnapshot(const uint32_t (&w)[kSnapWords], CivSnapshot& s);
void SerializeSnapshot(const CivSnapshot& s, uint32_t (&w)[kSnapWords]);
struct CivStore {
    ScriptHook::Util::SavedSettings<kSnapWords> store;
    CivStore() : store(kStoreTagCiv, 1, "civ-a.bin", "civ-b.bin") {}
    bool Load(CivSnapshot& out) {
        uint32_t w[kSnapWords]{};
        if (!store.Load(w)) return false;
        ParseSnapshot(w, out);
        return out.valid;
    }
    bool Save(const CivSnapshot& s) {
        uint32_t w[kSnapWords]{};
        SerializeSnapshot(s, w);
        return store.Save(w);
    }
    void Invalidate() {
        const uint32_t w[kSnapWords]{};
        // Honour the result (AUDIT-H H-02): a failed write leaves
        // the consumed snapshot in the other journal slot, where
        // the next boot would re-restore it once. Retry the write
        // ONCE immediately; if it still fails, count it for the
        // stations.txt line (SaveStationLog) — the restore that
        // called this has already completed in memory, so the
        // failure is reported, never propagated.
        if (store.Save(w)) return;
        if (store.Save(w)) return;
        ++g_civInvalidateFailures;
        g_stationLogDirty = true;
    }
};


// Parsed duty-store record (core.cpp): ParseDutyWords validates
// the persisted words into this selection; DutyStore::Load
// applies it to g_core, and the boot self-test exercises the
// parse directly against crafted words (audit P2, 2026-10-27).
struct DutyParsed {
    bool onDuty = false;
    int32_t agency = 0;
    int32_t station = 4;
    uint32_t evTotal = 0;
    bool agencyExplicit = false;
    int32_t selAgency = 0;
    int32_t loadoutIdx = 0;
    int32_t snapshotState = 0;
};
DutyParsed ParseDutyWords(const uint32_t (&w)[8]);

// ---------- cross-unit globals + prototypes (split: selftest) ----------
extern bool g_mrpdMpRan;

extern int32_t g_dmBlockCount;
void CaptureSnapshot(Ped ped, CivSnapshot& s);
int32_t CpFollowDistValue();
// NOT FOUND: CpFollowStyleName
bool CpMimicLeft();
bool CpReposBehind();
// NOT FOUND: DlsFleetModel
bool HeadlightProbesSelfTest();
// NOT FOUND: LockerMenuRowDesc
void Notify(const char* text);
// FEED-Q (2026-11-15): the stacking feed queue behind Notify()
// (core.cpp). Pending lines ring in FIFO order; the Run loop
// drains at most one post per ~2 s. The single-instance lines
// (NotifyStage / NotifyMute / NotifyTone / NotifyDoor) bypass
// the queue entirely — they echo the player's own presses.
struct FeedQueue {
    static constexpr int32_t kCap = 6;      // pending lines, max
    static constexpr int32_t kTextCap = 256; // chars per line
    char text[kCap][kTextCap];
    int32_t head;      // ring index of the oldest pending line
    int32_t count;     // pending lines
    int32_t lastPostAt; // game timer of the last actual post
    bool postedOnce;
};
enum FeedOfferResult : int32_t {
    kFeedPostNow = 0,       // queue empty + quiet: post it now
    kFeedQueued = 1,        // enqueued behind the pending lines
    kFeedQueuedDropped = 2, // enqueued; the OLDEST was dropped
};
// droppedBuf (FeedQueue::kTextCap) receives the dropped line's
// text when the result is kFeedQueuedDropped.
int32_t FeedQueueOffer(FeedQueue& q, const char* text, int32_t now,
                       char* droppedBuf);
bool FeedQueueTake(FeedQueue& q, int32_t now, char* out);
void FeedQueueTick();
void ParseSnapshot(const uint32_t (&w)[kSnapWords], CivSnapshot& s);
bool PlayerReady(Ped& ped);
void SerializeSnapshot(const CivSnapshot& s, uint32_t (&w)[kSnapWords]);
bool StationLogSaveDue(bool dirty, uint32_t now, uint32_t lastSaveAt);
bool StoreTagsSelfTest();
int32_t TmValidCount();
void TmValidateCatalog();
int32_t PedMenuRowCount();
int32_t TrafficStopInfoRowCount();
int32_t PedInfoRowCount();
int32_t PulloverMenuRowCount();
const char* CpFollowStyleName();

// ---------- shared declarations (split: moved verbatim) ----------

void DrawText(const char* text, float x, float y, float scale, int r, int g,
              int b);
void DrawTextC(const char* text, float x, float y, float scale, int r, int g,
               int b);
Vehicle OfficerVehicle(Ped ped);
const char* VehicleModelKey(uint32_t hash);
const char* VehicleModelName(uint32_t hash);

void CompuLiteTick();
void CompGateLogPush(int32_t now);
void DrawTextF(const char* text, float x, float y, float scale, int32_t font,
               int r, int g, int b);
bool NavStep(int32_t action, int32_t& nextRepeat);
PersonaRec* StopDriverPersona();
const char* LicenseStateName(int32_t license);
void RecPersonName(uint32_t seed, int32_t gender, StrBuf& out);
void RecDob(uint32_t seed, int32_t& d, int32_t& m, int32_t& y);
// The firearm traits (the 2026-10-30 design addition): pure
// seed derivations in the RecDob idiom — carries reads the
// seed's carry residue; the licence reads the SAME wanted
// residue generation stamps, so an unlicensed carrier is
// always a persona from the can-be-wanted class.
bool PersonaSeedCarries(uint32_t seed);
bool PersonaSeedFirearmLicensed(uint32_t seed);
// Contraband (extended scan X-6, 2026-11-14): the same
// seed-derivation idiom — a category bitmask (bit 0 drugs,
// bit 1 illicit goods) present on the carry rate's class of
// personas (1 in 8), stamped at generation like the firearm
// traits. The Questions page's over-denial reads it; the
// frisk and vehicle-search rolls are seeded by it.
uint32_t PersonaSeedContraband(uint32_t seed);
// Impairment derivation (extended scan X-1, 2026-11-14): the
// shipped stop distribution as a pure function of its four
// draws — a in [0,100): a >= 85 over the limit (8 + overDraw,
// overDraw in [0,8)), a >= 70 under it (3 + underDraw,
// underDraw in [0,5)), else sober; drugs = drugDraw < 20.
// GeneratePersona rolls it once per persona; the boot
// self-test pins the bracket edges.
void PersonaImpairFromRolls(int32_t a, int32_t overDraw,
                            int32_t underDraw, int32_t drugDraw,
                            int32_t& bac, int32_t& drugs);
// Fail-to-provide (Traffic Policer, ini FailToProvideChance
// = 15): the refusal trait's pure gate — a draw in [0,100)
// under 15 refuses. Rolled once at generation beside the
// impairment draws; pinned in the boot battery.
bool PersonaImpairRefuses(int32_t refuseDraw);
// G-D2 (2026-11-14): the per-person seed mix (pure; defined
// beside the two derivations above). Generation folds the
// first-sighting position sum, the ped's model hash and a
// never-reused generation counter into the seed, so identity
// is per-person, not per-place.
uint32_t PersonaSeedMix(uint32_t posSum, uint32_t model,
                        uint32_t counter);


extern bool g_mrpdMpEntered;
extern StationBlipNatives g_stationBlipNat;
extern Phase2Natives g_p2n;
void CaptureReplayControls();
void CaptureWeaponWheelControls();
void ChkMenuAdjustLayout(int32_t dir);
void ChkMenuFooter(StrBuf& out);
void ChkMenuRowValue(StrBuf& value);
void CornerHintPost(const char* text);
void ProbePhase2Natives();
void ProbeStationBlipNatives();
void ProbeStopNatives();
void PursuitTmPropsCleared();
void TmDeletePlacedAt(int32_t idx);
void TmHardenPlaced(Object obj);
void TmInit();
bool TmRegisterPlaced(Object obj, uint32_t model, int32_t cat);
void TrafficTick();


bool ContactSubjectOwned();
float Dist3(const Vector3& a, const Vector3& b);

void EmsSuggestionText(StrBuf& out);
bool BlipHandleIsLive(Blip h);
void ProbeCalloutNatives();
// The A2 arrest gate's ped-level form (callouts.cpp):
// true when ped is the live A2 armed single whose engage
// has not resolved — arrest-claim paths refuse him until
// a ring (or the Drop verb) resolves the engage.
bool CalloutPedArrestGated(Ped ped);

Vector3 CalloutOffset(Vector3 a, float heading, float fwd, float side);
void DrawDispatchBox(float bottom, float w, int32_t rows,
                     const char* const* texts, const int32_t (*rgb)[3],
                     bool rect);

int32_t ResolveInventory(int32_t agency, int32_t loadoutIdx);

bool XmlStrEq(const char* a, const char* b);


extern CivSnapshot g_civ;
extern CivStore* g_civStore;
void ApplyCharLook(Ped ped);
bool CaptureFace(Ped ped, CivSnapshot& s);
int32_t CharSlotLiveCount(Ped ped, int32_t s);
int32_t DisplayAgency();
void HlLogPush(const char* text);
void NotifyMute(const char* text);
void NotifyStage(const char* text);
void NotifyTone(const char* text);
void RestoreFaceApply(Ped ped);
bool SaveCapturedFace(bool present);
void StationLogFlush();
bool ThefeedRemoveReady();
void HeadlightTick();


void ApplyPendingAgency();
void GeneratePersona(PersonaRec& p);
// The write-path persona seam (extended scan X-4,
// 2026-11-14): PersonaEnsureSlot only RESERVES — generation
// is deferred to the core tick — so a writer that ensures
// and reads in the same call writes to a record that does
// not exist yet and the write lands nowhere (first-contact
// callout flees took no wanted; custody's seed link could
// silently never land). PersonaEnsureGenerated ensures AND
// generates synchronously; it is for tick-context WRITE
// paths only (callout / pursuit / custody writers) — read
// paths and the API handlers keep the lazy form. Returns
// the slot, or -1 on a genuine failure (pool full, or the
// ped no longer exists).
int32_t PersonaEnsureGenerated(int32_t ped);
// The impairment setter (extended scan X-1): force a ped's
// persona alcohol / drug levels — the DUI checkpoint's
// seeding and the DUI callout variants author impaired
// drivers through here (Traffic Policer's
// SetPedAlcoholLevel shape). Ensure-generates first; false
// when no persona can be had.
bool PersonaForceImpairment(int32_t ped, int32_t bac,
                            bool drugs);
void MrpdIplTick();
void MrpdWantedTick();
void SaveStationLog();
void StationAccessTick();
void StationBlipsTick();
uint32_t DmBufU32(const uint8_t* b, uint64_t off);
bool DmReadBytes(uint64_t addr, uint64_t size, uint8_t* out);


extern bool g_sceneSirenOwnsSync;

bool EmsPatientOwned(Ped ped);
void ContactClear();
int32_t CpFollowDistIdx();
int32_t CpFollowStyleIdx();
void CpFollowStyleParams(float& speed, int32_t& mode);
int32_t TrafficStopQuestionsRowCount();
void PulloverTick();



bool ContactDriverOut();
void ContactLetGo();
bool ContactPedContext(Ped ped, bool ready);
bool ContactPedLive();
bool ContactWindowLive();
uint32_t& SubAskMask();
bool& SubBreathDone();
bool& SubFriskFound();
int32_t& SubFriskCount();
int32_t* SubFriskItems();
bool& SubIdRequested();
int32_t& SubImpairBac();
bool& SubImpairDrugs();
bool& SubImpairRolled();
int32_t& SubOffenceIdx();
uint32_t& SubOffenceMask();
bool& SubOrderedOut();
int32_t& SubQuestionIdx();
bool& SubSwabDone();
bool& SubTestRefused();
bool& SubTicketIssued();
bool& SubVehInsValid();
bool& SubVehRecRolled();
bool& SubVehRegValid();
PersonaRec* SubjectPersona();

void DispatchMenuFooter(StrBuf& out);
void DispatchMenuRow(int32_t row, const char*& label, StrBuf& value);
void PedInfoFooter(StrBuf& out);
void PedInfoRow(int32_t row, const char*& label, StrBuf& value);
void PedMenuActivateRow(int32_t row);
void PedMenuAdjustRow(int32_t row, int32_t dir);
void PedMenuFooter(StrBuf& out);
void PedMenuRow(int32_t row, const char*& label, StrBuf& value);
void PulloverMenuActivateRow(int32_t row);
void PulloverMenuAdjustRow(int32_t row, int32_t dir);
void PulloverMenuFooter(StrBuf& out);
void PulloverMenuRow(int32_t row, const char*& label, StrBuf& value);
void SearchMenuActivateRow(int32_t row);
void SearchMenuFooter(StrBuf& out);
void SearchMenuRow(int32_t row, const char*& label, StrBuf& value);
int32_t SearchMenuRowCount();
void TestsMenuActivateRow(int32_t row);
void TestsMenuAdjustRow(int32_t row, int32_t dir);
void TestsMenuFooter(StrBuf& out);
void TestsMenuRow(int32_t row, const char*& label, StrBuf& value);
int32_t TestsMenuRowCount();
bool TestsPageAvailable();
void TrafficStopInfoFooter(StrBuf& out);
void TrafficStopInfoRow(int32_t row, const char*& label, StrBuf& value);
void TrafficStopMenuActivateRow(int32_t row);
void TrafficStopMenuAdjustRow(int32_t row, int32_t dir);
void TrafficStopMenuFooter(StrBuf& out);
void TrafficStopMenuRow(int32_t row, const char*& label, StrBuf& value);
bool TrafficStopPageAvailable();
void TrafficStopQuestionsActivateRow(int32_t row);
void TrafficStopQuestionsFooter(StrBuf& out);
void TrafficStopQuestionsRow(int32_t row, const char*& label, StrBuf& value);
void VehicleMenuActivateRow(int32_t row);
void VehicleMenuFooter(StrBuf& out);
void VehicleMenuRow(int32_t row, const char*& label, StrBuf& value);
int32_t VehicleMenuRowCount();
bool VehiclePageAvailable();

extern uint32_t g_frameNo;
void EnsureMenuTitleFont();
void DrawMenu();
void CornerHintDraw();
// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): true iff the CornerHint bar draws this
// frame — a hint was posted in this frame and the text is
// non-empty. Read-only.
bool CornerHintLive();

