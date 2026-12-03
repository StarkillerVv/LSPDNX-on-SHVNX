// LSPDNX — Tools: Speed Radar + ALPR.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Radar + ALPR section).
#include "core.h"
#include "dls.h"
#include "doorlock.h"
#include "menu.h"
#include "pullover.h"
#include "tm_tables.h"

// ===========================================================================
// Radar + ALPR (RADAR-ALPR-PREP.md / RADAR-ALPR.md)
//
// Two BejoIjo ports under one Tools page: Speed Radar (bottom-
// centre live readout, zone clocking, overspeed capture card +
// flag into the pullover targeting) and ALPR (four quadrant
// cameras, plate flags from
// the CompuLite vehicle cache — the one truth). Both run only on
// duty in a DLS-fleet police vehicle, both auto-suspend while a
// traffic stop is live (the suspend predicate also names the
// menu/shell/scene contexts; pursuit and callout states do not
// exist yet — they join ToolsSuspended when those subsystems
// land, which is the honest seam, named in RADAR-ALPR.md).
// The Speedgun (VST-14, prep 4) is the radar sweep's on-foot
// variant under the same page: on duty ON FOOT, a 30-degree
// cone around the gameplay camera's aim out to a fixed 100 m,
// the same bottom-centre readout slot and the same overspeed
// capture path. It shares the sweep state and the readout with
// the radar, so the two are never switched on together.
// ===========================================================================

struct ToolsNatives {
    bool probed = false;
    bool getAllVeh = false;  // GET_ALL_VEHICLES
    bool playSound = false;  // PLAY_SOUND_FRONTEND
    bool vehColours = false; // GET_VEHICLE_COLOURS
    bool msgText = false;    // END_TEXT_COMMAND_THEFEED_POST_
                             // MESSAGETEXT (the capture card)
    bool camCoord = false;   // GET_GAMEPLAY_CAM_COORD (gun aim)
    bool camRot = false;     // GET_GAMEPLAY_CAM_ROT (gun aim)
};
ToolsNatives g_tn;
void ToolsProbeNatives() {
    if (g_tn.probed) return;
    g_tn.probed = true;
    g_tn.getAllVeh = nativeIsAvailable(0xa0547b659f4e7b59ULL);
    g_tn.playSound = nativeIsAvailable(0x91dfc8f68f6d9b05ULL);
    g_tn.vehColours = nativeIsAvailable(0xdca20dba52b32eecULL);
    g_tn.msgText = nativeIsAvailable(0x3b81b9627e7885cfULL);
    g_tn.camCoord = nativeIsAvailable(0xcb284f809b594322ULL);
    g_tn.camRot = nativeIsAvailable(0x9c0ed16b4f524508ULL);
}
// natives.h wrappers this section calls (each verified in dev_ng
// + shipped usage before use — see RADAR-ALPR.md):
//   GET_ENTITY_SPEED      commands_entity.sch:284, 0x207d53f9e0190691
//   GET_ALL_VEHICLES      the Traffic Manager's census probe
//   PLAY_SOUND_FRONTEND   commands_audio.sch:594, 0x91dfc8f68f6d9b05;
//                         shipped usage: openallinteriorsnx
//                         mg_vendor.sc ("HUD_FRONTEND_DEFAULT_SOUNDSET")
//   GET_VEHICLE_COLOURS   commands_vehicle.sch:1496,
//                         0xdca20dba52b32eec; shipped usage:
//                         util_vehicle_catalog.sch (LSC paint)
//   GET_VEHICLE_NUMBER_PLATE_TEXT comes through the records
//   layer's VehPlateOf (probe g_cn.plateText).
//   GET_GAMEPLAY_CAM_COORD / GET_GAMEPLAY_CAM_ROT  the
//                         Traffic Manager's and DoorLock's
//                         probes (traffic_manager.cpp:60-61,
//                         doorlock.cpp:924-925) — the
//                         speedgun's aim frame (VST-14).

// ---------- settings (journaled store, tag LXP9) ----------------
// Words: 0 radar on, 1 ALPR on, 2 retired (the Radar Mode
// word — the mode option was removed 2026-11-16 and the
// radar is always Auto; the slot stays in the layout, is
// written 0 and is never consulted), 3 threshold (display
// units, steps of 5, 5..200), 4 units (0 MPH, 1 KPH),
// 5 shared radius in metres
// (steps of 5, 10..100, default 70 — the radar sweep's range
// AND the ALPR read envelope read this one value; added
// 2026-10-19 in a spare word, so a pre-amendment record's 0
// sanitizes to the 70 default and nothing else moves),
// 6 the DLS master switch's OFF marker, 7 speedgun on (added
// in the last spare word: a pre-amendment record's 0 decodes
// as Speedgun Off and nothing else moves).
// Defaults (2026-11-16, his order): radar + ALPR OFF,
// threshold 70, MPH — the PC INIs defaulted both toggles on;
// the compiled-in defaults no longer match them.
int32_t ToolsSanitizeThresh(int32_t v) {
    if (v < 5) v = 5;
    if (v > 200) v = 200;
    return (v + 2) / 5 * 5;
}
int32_t ToolsSanitizeRadius(int32_t v) {
    if (v <= 0) return 70; // legacy record: the spare word was 0
    if (v < 10) v = 10;
    if (v > 100) v = 100;
    return (v + 2) / 5 * 5;
}
void ToolsPack(const int32_t v[8], uint32_t (&w)[8]) {
    for (int32_t i = 0; i < 8; ++i) w[i] = uint32_t(v[i]);
}
void ToolsUnpack(const uint32_t (&w)[8], int32_t v[8]) {
    for (int32_t i = 0; i < 8; ++i) v[i] = int32_t(w[i]);
    v[0] = v[0] ? 1 : 0;
    v[1] = v[1] ? 1 : 0;
    if (v[2] < 0 || v[2] > 3) v[2] = 0;
    v[3] = ToolsSanitizeThresh(v[3]);
    v[4] = v[4] ? 1 : 0;
    v[5] = ToolsSanitizeRadius(v[5]);
    // Word 6 = the DLS master switch's OFF marker (2026-11-01):
    // zero — every record written before the field existed, and
    // every fresh record — decodes as DLS On, the default.
    v[6] = v[6] ? 1 : 0;
    // Word 7 = speedgun on (VST-14): zero — every record
    // written before the field existed — decodes as Speedgun
    // Off; the gun is a fresh feature, off until the officer
    // switches it on himself.
    v[7] = v[7] ? 1 : 0;
}
ToolsStore* g_toolsStore = nullptr;
bool ToolsStoreSelfTest() {
    const int32_t in[8] = {1, 0, 2, 115, 1, 85, 1, 1};
    uint32_t w[8];
    ToolsPack(in, w);
    int32_t out[8];
    ToolsUnpack(w, out);
    for (int32_t i = 0; i < 8; ++i)
        if (out[i] != in[i]) return false;
    // Migration: a pre-amendment record (word 5 = 0) loads the
    // radius default and leaves the other words untouched. The
    // same record shape predates the DLS switch: its word 6 is
    // zero, which must decode as DLS On (lv[6] == 0 = not off) —
    // the v0.9.3 tools file loads with DLS enabled. Its word 7
    // is zero too, which must decode as Speedgun Off.
    uint32_t legacy[8] = {1, 1, 0, 70, 0, 0, 0, 0};
    int32_t lv[8];
    ToolsUnpack(legacy, lv);
    if (lv[5] != 70 || lv[0] != 1 || lv[3] != 70 || lv[6] != 0 ||
        lv[7] != 0)
        return false;
    return ToolsSanitizeThresh(73) == 75 && ToolsSanitizeThresh(3) == 5 &&
           ToolsSanitizeThresh(999) == 200 &&
           ToolsSanitizeRadius(0) == 70 && ToolsSanitizeRadius(7) == 10 &&
           ToolsSanitizeRadius(999) == 100 && ToolsSanitizeRadius(73) == 75;
}

// ---------- shared math (pure; the self-test's ground) --------
// Zone of a cruiser-relative point from its forward/lateral
// projections (the StopCandidate frame: fx = -sin h, fy = cos h
// forward; right = (fy, -fx)). 0 = deadband, 1 front, 2 left,
// 3 rear, 4 right. The dominant axis decides, ties go to the
// forward/rear axis — PC radar zones are 90-degree quadrants.
int32_t ToolsZoneOf(float fwdC, float latC) {
    const float af = fwdC < 0 ? -fwdC : fwdC;
    const float al = latC < 0 ? -latC : latC;
    if (af * af + al * al < 4.0f) return 0; // inside 2 m: no zone
    if (af >= al) return fwdC >= 0 ? 1 : 3;
    return latC < 0 ? 2 : 4;
}
// Quadrant for the ALPR cameras: 0 FL, 1 FR, 2 RL, 3 RR.
int32_t ToolsQuadrantOf(float fwdC, float latC) {
    return (fwdC >= 0 ? 0 : 2) + (latC >= 0 ? 1 : 0);
}
int32_t ToolsSpeedDisp(float mps, int32_t units) {
    const float v = mps * (units ? 3.6f : 2.23694f);
    return int32_t(v + 0.5f);
}
// The speedgun's reach (VST-14): PC's gun clocks to 100 m —
// a fixed figure of the instrument, NOT the shared Radius
// setting (that value is the cruiser's sweep range and the
// ALPR envelope; the gun does not read it).
constexpr float kToolsGunRangeM = 100.0f;
// Speedgun cone membership: is the target offset (dx, dy, in
// the officer's ground frame) inside the gun's 30-degree cone
// around the aim forward (fx, fy, a ground unit vector) and
// inside the gun's range? Kept in squares throughout —
// cos^2(30 deg) = 3/4 exactly, so no root and no trig. Inside
// 2 m there is no aim direction to fail (the zone test's
// deadband class: a car at the officer's feet is clocked).
bool ToolsGunInCone(float dx, float dy, float fx, float fy) {
    const float d2 = dx * dx + dy * dy;
    if (d2 > kToolsGunRangeM * kToolsGunRangeM) return false;
    if (d2 < 4.0f) return true; // inside 2 m: no direction
    const float dot = dx * fx + dy * fy;
    if (dot <= 0.0f) return false;
    return dot * dot >= 0.75f * d2;
}
bool ToolsRadarSelfTest() {
    if (ToolsZoneOf(10.0f, 0.0f) != 1) return false;
    if (ToolsZoneOf(-10.0f, 0.0f) != 3) return false;
    if (ToolsZoneOf(0.0f, -10.0f) != 2) return false;
    if (ToolsZoneOf(0.0f, 10.0f) != 4) return false;
    if (ToolsZoneOf(7.0f, -8.0f) != 2) return false;
    if (ToolsZoneOf(1.0f, 0.5f) != 0) return false;
    if (ToolsQuadrantOf(5.0f, -5.0f) != 0) return false;
    if (ToolsQuadrantOf(5.0f, 5.0f) != 1) return false;
    if (ToolsQuadrantOf(-5.0f, -5.0f) != 2) return false;
    if (ToolsQuadrantOf(-5.0f, 5.0f) != 3) return false;
    if (ToolsSpeedDisp(10.0f, 0) != 22) return false;
    if (ToolsSpeedDisp(10.0f, 1) != 36) return false;
    // Speedgun cone (VST-14), aim forward = +x: dead ahead at
    // mid range and at the 100 m edge reads; past the edge,
    // behind the officer, and at 45 degrees (outside the
    // 30-degree cone) do not; a 2:1 offset (26.6 degrees,
    // cos^2 = 0.8) reads; the 2 m deadband reads at any aim.
    if (!ToolsGunInCone(50.0f, 0.0f, 1.0f, 0.0f)) return false;
    if (!ToolsGunInCone(100.0f, 0.0f, 1.0f, 0.0f)) return false;
    if (ToolsGunInCone(101.0f, 0.0f, 1.0f, 0.0f)) return false;
    if (!ToolsGunInCone(80.0f, 40.0f, 1.0f, 0.0f)) return false;
    if (ToolsGunInCone(60.0f, 60.0f, 1.0f, 0.0f)) return false;
    if (ToolsGunInCone(-50.0f, 0.0f, 1.0f, 0.0f)) return false;
    if (!ToolsGunInCone(1.0f, 0.5f, 0.0f, 1.0f)) return false;
    return true;
}

// ---------- ALPR flags ----------------------------------------
// Flag codes (VehRec.alprFlag, ToolsAlprFlagText's space).
const char* ToolsAlprFlagText(int32_t flag) {
    switch (flag) {
    case 1: return "Registration expired";
    case 2: return "No registration";
    case 3: return "Insurance expired";
    case 4: return "No insurance";
    case 5: return "Stolen vehicle";
    case 6: return "Owner wanted";
    case 7: return "Owner: no licence";
    case 8: return "Owner: licence expired";
    case 9: return "Owner: licence suspended";
    case 10: return "Owner: licence revoked";
    default: return "Clear";
    }
}
// The one stolen test in the flag's own code space
// (extended scan X-2, 2026-11-14): 5 is "Stolen vehicle";
// 1 is "Registration expired" and must never read as
// stolen — a caller comparing against 1 (Run Plate did)
// announces an expired car STOLEN and a stolen car clean.
bool ToolsAlprFlagIsStolen(int32_t flag) { return flag == 5; }
// Deterministic stream off the plate hash (xorshift32) — a
// plate's roll is a pure function of the plate, so it is stable
// across sessions and identical wherever it is consulted.
uint32_t ToolsStreamNext(uint32_t& s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
// The BejoIjo roll for a plate the store has never seen
// (ALPRLite.ini: hit probability 20%; categories registration
// 25 / insurance 25 / stolen 15 / owner wanted 10 / owner
// licence 25; subtypes none 30 / expired 70 on both paperwork
// categories, licence none 20 / expired 50 / suspended 30).
int32_t ToolsAlprRollFresh(const char* plate) {
    uint32_t s = PlateHash(plate) ^ 0xA17B3C9Du;
    if (!s) s = 0x1B56C4E9u;
    if (ToolsStreamNext(s) % 100 >= 20) return 0;
    const uint32_t cat = ToolsStreamNext(s) % 100;
    if (cat < 25)
        return ToolsStreamNext(s) % 100 < 30 ? 2 : 1;
    if (cat < 50)
        return ToolsStreamNext(s) % 100 < 30 ? 4 : 3;
    if (cat < 65) return 5;
    if (cat < 75) return 6;
    const uint32_t sub = ToolsStreamNext(s) % 100;
    return sub < 20 ? 7 : sub < 70 ? 8 : 9;
}
// The flag a plate's STANDING truth carries (the record was
// already in the store — §19's roll, a computer lookup, a court
// outcome): one flag wins, operational priority stolen >
// registration > insurance > owner. Owner facts come from the
// durable person record when one exists (ownerWanted >= 0);
// otherwise light deterministic rates off the plate (2% wanted,
// 5% licence trouble) so an unknown owner is usually clean.
int32_t ToolsAlprFlagFromTruth(bool insValid, bool regValid, bool stolen,
                               int32_t ownerWanted, int32_t ownerLicense,
                               const char* plate) {
    if (stolen) return 5;
    uint32_t s = PlateHash(plate) ^ 0x5EEDF1A6u;
    if (!s) s = 0x2545F491u;
    if (!regValid) return ToolsStreamNext(s) % 100 < 30 ? 2 : 1;
    if (!insValid) return ToolsStreamNext(s) % 100 < 30 ? 4 : 3;
    if (ownerWanted > 0) return 6;
    if (ownerLicense >= 0) {
        if (ownerLicense == 0 || ownerLicense == 1) return 7;
        if (ownerLicense == 2) return 8;
        if (ownerLicense == 4) return 9;
        if (ownerLicense == 5) return 10;
        return 0;
    }
    const uint32_t r = ToolsStreamNext(s) % 1000;
    if (r < 20) return 6;
    if (r < 70) {
        const uint32_t sub = ToolsStreamNext(s) % 100;
        return sub < 20 ? 7 : sub < 70 ? 8 : 9;
    }
    return 0;
}
// The ALPR owner-flag stamp's field set (extended scan
// X-10, 2026-11-14): what a flag >= 6 writes onto the owner
// — flag 6 wanted; flags 7–10 a licence state (7 -> 1,
// 8 -> 2, 9/10 -> 4; flag 10's truth source is licence 5
// but the shipped stamp writes 4 — preserved verbatim).
// One pure source for BOTH the durable stamp in the consult
// below and its live-persona mirror, so the two can never
// diverge in what they carry. (The G-D1 migration carries
// licence + suspension months on the bind path; the stamp
// writes no months and the live record has no such field,
// so months are not part of this set.)
bool ToolsAlprStampValues(int32_t flag, bool& stampsWanted,
                          int32_t& license) {
    stampsWanted = flag == 6;
    license = -1;
    if (flag >= 7 && flag <= 10)
        license = flag == 7 ? 1 : flag == 8 ? 2 : 4;
    return stampsWanted || license >= 0;
}
// The consult: fills the record's remembered flag on first
// sight and returns it. A fresh record takes the BejoIjo roll
// and the roll WRITES the record (paperwork/stolen booleans, and
// a durable person record for owner flags) so the computer,
// the §19 stop roll and the ALPR can never disagree — one
// truth, kept in the cache.
int32_t ToolsAlprFlagFor(int32_t slot, bool existed) {
    VehRec& r = g_vehRecs[slot];
    if (r.alprSet) return r.alprFlag;
    int32_t flag = 0;
    if (!existed) {
        flag = ToolsAlprRollFresh(r.plate);
        r.regValid = true;
        r.insValid = true;
        r.stolen = false;
        if (flag == 1 || flag == 2) r.regValid = false;
        else if (flag == 3 || flag == 4) r.insValid = false;
        else if (flag == 5) {
            r.stolen = true;
            r.borrowed = false; // the ALPR's stolen verdict
                                // supersedes the borrowed roll
        }
        else if (flag >= 6) {
            // The owner's gender comes from his persona, not
            // the seed bit (G-D1 Trap 1): after a creation
            // binding the owner IS the driver in the seat.
            const int32_t pr = RecEnsure(r.ownerSeed,
                                         VehOwnerGender(r));
            if (pr >= 0) {
                bool sw = false;
                int32_t sl = -1;
                ToolsAlprStampValues(flag, sw, sl);
                if (sw) g_recPersons[pr].wanted = 1;
                if (sl >= 0) g_recPersons[pr].license = sl;
                RecPersonsSave();
                RecSyncLog();
                // X-10 (P4 F-3): mirror the stamp into the
                // owner's LIVE persona when one is already
                // resolved — the stamp used to write the
                // durable record only, so a driver whose
                // persona predated it disagreed with himself
                // for the rest of the session (the stop gate
                // reads the live record; the computer reads
                // durable-first). Same field set as the
                // stamp, from the same helper, so the mirror
                // can never carry more or less than the
                // stamp wrote.
                if (PersonaRec* live =
                        RecLivePersona(r.ownerSeed)) {
                    if (sw) live->wanted = 1;
                    if (sl >= 0) live->license = sl;
                    g_core.dirty = true;
                }
            }
        }
    } else {
        int32_t ow = -1, ol = -1;
        const int32_t pr = RecFind(r.ownerSeed);
        if (pr >= 0) {
            // Decision 2: the flag derives from the owner's
            // licence as it stands NOW — a served term reads
            // restored, never as a live suspension.
            RecEvaluateSuspension(pr);
            ow = g_recPersons[pr].wanted;
            ol = g_recPersons[pr].license;
        }
        flag = ToolsAlprFlagFromTruth(r.insValid, r.regValid, r.stolen,
                                      ow, ol, r.plate);
    }
    r.alprFlag = flag;
    r.alprSet = true;
    return flag;
}
bool ToolsAlprSelfTest() {
    // Determinism: the same plate rolls the same flag twice.
    if (ToolsAlprRollFresh("81TST422") != ToolsAlprRollFresh("81TST422"))
        return false;
    const int32_t f = ToolsAlprRollFresh("81TST422");
    if (f < 0 || f > 10) return false;
    // Distribution: over 200 synthetic plates the hit rate sits
    // in a loose band around the INI's 20% (deterministic — the
    // count cannot drift between runs).
    int32_t hits = 0;
    for (int32_t i = 0; i < 200; ++i) {
        StrBuf p;
        p.Add("SYN");
        p.Num(1000 + i);
        if (ToolsAlprRollFresh(p.buf) != 0) ++hits;
    }
    if (hits < 10 || hits > 70) return false;
    // Truth derivation: stolen wins; invalid paperwork maps to
    // its category; a clean record with a clean owner is clear;
    // a recorded suspension surfaces as flag 9.
    if (ToolsAlprFlagFromTruth(true, true, true, -1, -1, "81TST422") != 5)
        return false;
    const int32_t fi =
        ToolsAlprFlagFromTruth(false, true, false, -1, -1, "81TST422");
    if (fi != 3 && fi != 4) return false;
    const int32_t fr =
        ToolsAlprFlagFromTruth(true, false, false, -1, -1, "81TST422");
    if (fr != 1 && fr != 2) return false;
    if (ToolsAlprFlagFromTruth(true, true, false, 0, 3, "81TST422") != 0)
        return false;
    if (ToolsAlprFlagFromTruth(true, true, false, 0, 4, "81TST422") != 9)
        return false;
    if (ToolsAlprFlagFromTruth(true, true, false, 1, 3, "81TST422") != 6)
        return false;
    // X-2: the stolen decision in the flag's own code
    // space — stolen iff 5; expired registration (1) and
    // every other flag are not stolen.
    if (!ToolsAlprFlagIsStolen(5)) return false;
    if (ToolsAlprFlagIsStolen(1)) return false;
    if (ToolsAlprFlagIsStolen(0)) return false;
    if (ToolsAlprFlagIsStolen(2)) return false;
    if (ToolsAlprFlagIsStolen(10)) return false;
    // X-10 stamp field set (the durable stamp and its live
    // mirror share this one source): 6 stamps wanted only;
    // 7/8/9/10 stamp licences 1/2/4/4; flags below 6 stamp
    // no person field.
    {
        bool sw = false;
        int32_t sl = -2;
        if (!ToolsAlprStampValues(6, sw, sl) || !sw || sl != -1)
            return false;
        if (!ToolsAlprStampValues(7, sw, sl) || sw || sl != 1)
            return false;
        if (!ToolsAlprStampValues(8, sw, sl) || sw || sl != 2)
            return false;
        if (!ToolsAlprStampValues(9, sw, sl) || sw || sl != 4)
            return false;
        if (!ToolsAlprStampValues(10, sw, sl) || sw || sl != 4)
            return false;
        if (ToolsAlprStampValues(0, sw, sl)) return false;
        if (ToolsAlprStampValues(5, sw, sl)) return false;
    }
    return true;
}

// ---------- colour names --------------------------------------
// The overspeed notification's colour word: the 27 paint ids
// shipped MG itself names (util_vehicle_catalog.sch's LSC paint
// selector, LSC_CHOICE_FOR_COLOUR inverted). An id outside the
// set names nothing — the notice carries the model alone rather
// than a guessed colour.
const char* ToolsColourName(int32_t id) {
    switch (id) {
    case 0: return "Black";
    case 1: return "Graphite";
    case 3: return "Silver";
    case 5: return "Blue Silver";
    case 12: return "Navy Blue";
    case 27: return "Red";
    case 28: return "Torino Red";
    case 36: return "Orange";
    case 38: return "Yellow";
    case 49: return "Dark Green";
    case 53: return "Green";
    case 57: return "Dark Blue";
    case 64: return "Light Blue";
    case 71: return "Purple";
    case 88: return "Gold";
    case 89: return "Brown";
    case 92: return "Cream";
    case 111: return "White";
    case 120: return "Chrome";
    case 134: return "Pink";
    case 135: return "Salmon";
    case 141: return "Matte Black";
    case 143: return "Matte Grey";
    case 145: return "Matte Red";
    case 151: return "Matte Green";
    case 158: return "Matte Blue";
    case 160: return "Matte Yellow";
    default: return nullptr;
    }
}

// ---------- Tools page menu hooks ------------------------------
int32_t ToolsMenuRowCount() { return kToolsDlsBase + DlsMenuRowCount(); }
void ToolsMenuRow(int32_t row, const char*& label, StrBuf& value) {
    ToolsStore* st = g_toolsStore;
    if (row >= kToolsDlsBase) {
        DlsMenuRow(row - kToolsDlsBase, label, value);
        return;
    }
    switch (row) {
    case 0:
        label = "ALPR";
        value.Add(st && st->alprOn ? "On" : "Off");
        break;
    case 1:
        label = "Speed Radar";
        value.Add(st && st->radarOn ? "On" : "Off");
        break;
    case 2:
        label = "Speedgun";
        value.Add(st && st->speedgunOn ? "On" : "Off");
        break;
    case 3:
        label = "Radius";
        if (st) {
            value.Num(st->radarRadius);
            value.Add(" m");
        } else value.Add("70 m");
        break;
    case 4:
        label = "Radar Threshold";
        if (st) {
            value.Num(st->radarThresh);
            value.Add(st->radarUnits ? " KPH" : " MPH");
        } else value.Add("70 MPH");
        break;
    default:
        label = "Radar Units";
        value.Add(st && st->radarUnits ? "KPH" : "MPH");
        break;
    }
}
void ToolsMenuAdjustRow(int32_t row, int32_t dir) {
    if (row >= kToolsDlsBase) {
        DlsMenuAdjustRow(row - kToolsDlsBase, dir);
        return;
    }
    ToolsStore* st = g_toolsStore;
    if (!st) return;
    // H-07: snapshot the persisted fields — the store is saved
    // below only when the press actually changed one (a clamped
    // Radius press at a bound used to write the store anyway).
    const int32_t wasOn = st->radarOn,
                  wasThresh = st->radarThresh,
                  wasUnits = st->radarUnits,
                  wasRadius = st->radarRadius, wasAlpr = st->alprOn,
                  wasGun = st->speedgunOn;
    switch (row) {
    case 0: st->alprOn = st->alprOn ? 0 : 1; break;
    case 1:
        st->radarOn = st->radarOn ? 0 : 1;
        // One sweep live at a time (prep 4): the radar and the
        // gun share the sweep state and the readout slot, so
        // switching one on switches the other off.
        if (st->radarOn) st->speedgunOn = 0;
        break;
    case 2:
        st->speedgunOn = st->speedgunOn ? 0 : 1;
        // The other half of the one-sweep rule (row 1's note).
        if (st->speedgunOn) st->radarOn = 0;
        break;
    case 3: {
        // Shared radius (radar range + ALPR envelope): 5 m
        // steps, CLAMPED 10..100 — no wrap; a range control
        // jumping 100 -> 10 on one press would be hostile. A
        // press that actually changes the value arms the 1 s
        // feedback ring at the officer vehicle.
        int32_t v = st->radarRadius + (dir > 0 ? 5 : -5);
        if (v > 100) v = 100;
        if (v < 10) v = 10;
        if (v != st->radarRadius) {
            st->radarRadius = v;
            ToolsRadiusMarkArm(v);
        }
        break;
    }
    case 4: {
        int32_t v = st->radarThresh + (dir > 0 ? 5 : -5);
        if (v > 200) v = 5;
        if (v < 5) v = 200;
        st->radarThresh = v;
        break;
    }
    default:
        // Flipping units converts the threshold (rounded to the
        // 5-step grid) so the trap the officer set is the trap
        // that stays set.
        st->radarUnits = st->radarUnits ? 0 : 1;
        st->radarThresh = ToolsSanitizeThresh(int32_t(
            float(st->radarThresh) *
                (st->radarUnits ? 1.60934f : 0.621371f) +
            0.5f));
        break;
    }
    if (st->radarOn != wasOn ||
        st->radarThresh != wasThresh || st->radarUnits != wasUnits ||
        st->radarRadius != wasRadius || st->alprOn != wasAlpr ||
        st->speedgunOn != wasGun)
        st->Save();
}
void ToolsMenuFooter(StrBuf& out) {
    if (g_menu.row >= kToolsDlsBase) {
        DlsMenuFooter(out);
        return;
    }
    out.Add("Radar + ALPR: police vehicle · Speedgun: on foot");
}

// ---------- cadence constants (optimization restructure) -------
// The Callouts optimization contract applied to Tools: polls
// are timer-based, nothing per-frame but housekeeping and
// drawing the prebuilt panels, enumeration only on a poll or
// an event.
constexpr int32_t kToolsPollMs = 250; // the Tools poll: the
// shipped radar sweep timer's own value, now shared by the
// context probe, the sweep and the ALPR scan schedule.
constexpr int32_t kToolsAlprDedupeMs = 60000; // a plate read
// within this window is not re-read or re-rolled (the flag's
// own lifetime class).
constexpr int32_t kToolsAlprMinScanMs = 2000; // ALPR scans
// never run closer together than the old fixed cadence.
constexpr int32_t kToolsAlprBackstopMs = 15000; // a parked
// cruiser still re-scans on this backstop.
constexpr int32_t kToolsAlprCardMs = 10000; // a plate card's
// total on-screen life from its read (StarkillerVv,
// 2026-11-14: "Leave it 10s.. now its like never going"). The
// pinned alert arms for exactly this long and the ticker
// stops drawing a read at this age. It is a hard cap: the
// 60 s dedupe means the same plate cannot be re-read — and
// so cannot re-push or re-pin — inside a card's life, so no
// refresh path can stretch a card past 10 s from its first
// display.
// (The CR-03 draws-off test switch, kToolsDrawsOffForCr03Test,
// is declared with the early constants — the stations.txt
// stamp reads it long before this section.)
constexpr float kToolsAlprMoveM2 = 100.0f; // 10 m of cruiser
// displacement since the last scan earns the next one.

// ---------- runtime state --------------------------------------
// Zero state is the closed state (the CompuLite rule: no NSDMIs
// on a global struct — zeroed fields are all "nothing running").
// One standing capture (Speed Radar full replace, 2026-10-19):
// the pack captures PER VEHICLE — every speeder gets its own
// beep + card + 60 s blip and stands until its window ends.
// There is no lock: a captured car simply cannot re-capture
// inside its own blip window.
ToolsState g_tools;
int32_t g_toolVehBuf[258]; // GET_ALL_VEHICLES scratch (cap word 0;
// [257] is a canary slot past the 256 handle slots — CR-03
// instrumentation for the W-01 ABI watch: ToolsEnumerate arms
// it before every call and counts a violation if the native
// wrote past the handles it was offered.

bool ToolsSuspended() {
    // The PC plugins suspend for stops and pursuits. Both
    // states are real: the stop state and — with the Pursuit
    // build — the pursuit state, which joins the predicate
    // here exactly as RADAR-ALPR.md named the seam. Menus, the
    // computer shell and the placement/scene contexts suspend
    // both systems too — their widgets never fight another UI.
    // The callout state NO LONGER suspends (2026-11-14, his
    // report "When a dispatch call accepted. Alpr and radar
    // turned off."): the CalloutBusy term stood here until
    // this build, so accepting a callout killed the tools
    // context — polls and readouts — for the callout's whole
    // duration, while the persisted alprOn/radarOn settings
    // were never written (they are written only by the Tools
    // menu toggles). The term is removed, exactly that term:
    // the officer keeps ALPR and radar through a callout
    // exactly as on patrol. CalloutBusy() itself survives —
    // the DUI checkpoint's named refusal still reads it.
    // Remaining terms: the stop, the menu, the computer
    // shell, TM placing, the scene builder, prop placement
    // and the pursuit.
    return StopActive() || g_menu.open || CompShellOpen() ||
           g_tm.placing || g_scene.active || g_place.active ||
           PursuitActive();
}
// The shared activity gate: on duty, in a DLS-fleet police
// vehicle (CompuLite's exact test), not suspended.
bool ToolsContext(Ped& pedOut, Vehicle& cruiserOut) {
    pedOut = 0;
    cruiserOut = 0;
    if (!g_toolsStore || !g_core.onDuty || ToolsSuspended())
        return false;
    Ped ped = 0;
    if (!PlayerReady(ped)) return false;
    const Vehicle veh = OfficerVehicle(ped);
    if (!veh) return false;
    const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    if (!DlsFleetFor(VehicleModelKey(model))) return false;
    pedOut = ped;
    cruiserOut = veh;
    return true;
}
void ToolsBeep(bool strong) {
    if (!g_tn.playSound) return;
    // The prep's weak/long beeps are PC .wav assets; the
    // no-assets doctrine maps them onto the frontend set this
    // port provably carries (shipped MG menu sounds): NAV_UP_DOWN
    // is the soft read blip, SELECT the alert tone. Names are
    // first-use items for hardware (RADAR-ALPR.md).
    AUDIO::PLAY_SOUND_FRONTEND(-1, strong ? "SELECT" : "NAV_UP_DOWN",
                               "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
}
Blip ToolsAddBlip(Vehicle veh) {
    if (!g_sn.blipAdd || !veh) return 0;
    Blip b = HUD::ADD_BLIP_FOR_ENTITY(veh);
    if (b) {
        BlipGraveyardForget(b);
        // Blip variety (2026-11-14): a flagged car is a wanted
        // star (58), steady — the pursuit primary flashes the
        // same star, and the flash is the distinction. The
        // dot's 0.6 scale becomes the glyph's full scale.
        BlipSetSprite(b, 58); // RADAR_TRACE_CRIM_WANTED
        if (g_sn.blipColour) HUD::SET_BLIP_COLOUR(b, 1); // red
        if (g_sn.blipScale) HUD::SET_BLIP_SCALE(b, 1.0f);
    }
    return b;
}
int32_t ToolsEnumerate() {
    if (!g_tn.getAllVeh) return 0;
    g_toolVehBuf[0] = 256;
    g_toolVehBuf[257] = 0x4C585043; // canary ("LXPC"), see above
    int32_t total = VEHICLE::GET_ALL_VEHICLES((Vehicle*)g_toolVehBuf);
    // CR-03 instrumentation: record the RAW outcome before the
    // defensive clamp — if this port's handler ever ignores the
    // size-prefix cap, the raw return / buf[0] / dead canary in
    // stations.txt is what proves it.
    ++g_toolsLog.enumCalls;
    if (total > g_toolsLog.enumMaxRaw) g_toolsLog.enumMaxRaw = total;
    if (g_toolVehBuf[0] > g_toolsLog.enumMaxBuf0)
        g_toolsLog.enumMaxBuf0 = g_toolVehBuf[0];
    if (total > 256) ++g_toolsLog.enumOver;
    if (g_toolVehBuf[257] != 0x4C585043) ++g_toolsLog.enumCanary;
    if (total < 0) total = 0;
    if (total > 256) total = 256;
    return total;
}
// The radar's flagged speeder, for the pullover tick's
// targeting preference: live flag, live vehicle, no stop
// already running (a stop on it retires the flag in the tick).
Vehicle ToolsFlaggedVehicle() {
    if (!g_tools.flagVeh || g_tools.flagUntil == 0) return 0;
    if (MISC::GET_GAME_TIMER() > g_tools.flagUntil) return 0;
    if (StopActive()) return 0;
    if (!ENTITY::DOES_ENTITY_EXIST(g_tools.flagVeh)) return 0;
    return g_tools.flagVeh;
}
// Point the preference mirror (flagVeh/flagBlip/flagUntil —
// the fields ToolsFlaggedVehicle and the pullover seam read)
// at the newest live capture, or clear it when no capture
// stands.
void ToolsFlagMirrorNewest(int32_t now) {
    int32_t best = -1;
    for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
        const ToolsCapture& c = g_tools.captures[i];
        if (!c.veh || now > c.until) continue;
        if (best < 0 || c.at > g_tools.captures[best].at) best = i;
    }
    if (best < 0) {
        g_tools.flagVeh = 0;
        g_tools.flagBlip = 0;
        g_tools.flagUntil = 0;
        return;
    }
    const ToolsCapture& c = g_tools.captures[best];
    g_tools.flagVeh = c.veh;
    g_tools.flagBlip = c.blip;
    g_tools.flagUntil = c.until;
}
// Expire captures whose blip window ended or whose vehicle is
// gone (blip removed with the entry); the mirror re-points if
// anything dropped.
void ToolsCapturePrune(int32_t now) {
    bool dropped = false;
    for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
        ToolsCapture& c = g_tools.captures[i];
        if (!c.veh) continue;
        if (now > c.until || !ENTITY::DOES_ENTITY_EXIST(c.veh)) {
            if (c.blip) StopRemoveBlip(c.blip);
            c.veh = 0;
            c.blip = 0;
            c.at = 0;
            c.until = 0;
            dropped = true;
        }
    }
    if (dropped) ToolsFlagMirrorNewest(now);
}
bool ToolsCapturedLive(Vehicle veh, int32_t now) {
    for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
        const ToolsCapture& c = g_tools.captures[i];
        if (c.veh == veh && now <= c.until) return true;
    }
    return false;
}
// Stand a new capture: its own 60 s blip (the INI's
// BlipDuration), the table's oldest entry evicted at capacity,
// and the preference mirror moves to it (it is the newest).
void ToolsCaptureAdd(Vehicle veh, int32_t now) {
    int32_t slot = -1, oldest = 0;
    for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
        if (!g_tools.captures[i].veh) {
            slot = i;
            break;
        }
        if (g_tools.captures[i].at < g_tools.captures[oldest].at)
            oldest = i;
    }
    if (slot < 0) {
        slot = oldest;
        if (g_tools.captures[slot].blip)
            StopRemoveBlip(g_tools.captures[slot].blip);
    }
    ToolsCapture& c = g_tools.captures[slot];
    c.veh = veh;
    c.blip = ToolsAddBlip(veh);
    c.at = now;
    c.until = now + 60000;
    ToolsFlagMirrorNewest(now);
}
void ToolsClearFlag() {
    // The stop claimed the preference car: retire ITS capture
    // entry (blip included — the stop's own blip takes over)
    // and re-point the mirror at the newest remaining capture.
    const Vehicle pv = g_tools.flagVeh;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (pv) {
        for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
            ToolsCapture& c = g_tools.captures[i];
            if (c.veh == pv) {
                if (c.blip) StopRemoveBlip(c.blip);
                c.veh = 0;
                c.blip = 0;
                c.at = 0;
                c.until = 0;
            }
        }
    }
    g_tools.flagVeh = 0;
    g_tools.flagBlip = 0;
    g_tools.flagUntil = 0;
    ToolsFlagMirrorNewest(now);
}
void ToolsClearAlert() {
    if (g_tools.alertBlip) StopRemoveBlip(g_tools.alertBlip);
    g_tools.alertBlip = 0;
    g_tools.alertVeh = 0;
    g_tools.alertUntil = 0;
    g_tools.alertPin = false;
}
// Arm the radius feedback ring (amendment, 2026-10-19): the
// anchor is the officer vehicle's position at adjust time
// (the ped's own position on foot); the ring stands 1 s.
void ToolsRadiusMarkArm(int32_t radius) {
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    const Vehicle veh = OfficerVehicle(ped);
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(veh ? veh : ped, false);
    g_tools.markX = p.x;
    g_tools.markY = p.y;
    g_tools.markZ = p.z;
    g_tools.markRadius = radius;
    g_tools.markUntil = MISC::GET_GAME_TIMER() + 1000;
}

// Emergency vehicles are not radar / ALPR subjects
// (StarkillerVv, 2026-10-19: "Emergency vehicle should not be
// subject to radar and alpr.. right now a police car his
// licence suspended.."). The class test is the tree's ONE
// emergency-fleet definition: the model table behind
// VehicleModelKey (kVehicleNames, "the table names the
// emergency fleet only" — police / sheriff / FIB / riot /
// ranger / ambulance / fire / air units). The pullover's own
// filter (StopCandidate) is NOT this test: it rejects on
// IS_VEHICLE_SIREN_AUDIO_ON — a service-STATE rule (an
// emergency vehicle with its siren running), which by design
// lets a silent police car be a stop candidate, and which
// would leave the flagged case wide open here (his police car
// was sitting at the station, sirens off). A police car is an
// emergency vehicle whether its sirens run or not, so both
// Tools systems gate on the model class.
bool ToolsEmergencyVehicle(Vehicle v) {
    if (!v) return false;
    return VehicleModelKey(uint32_t(ENTITY::GET_ENTITY_MODEL(v))) !=
           nullptr;
}

// ---------- radar ----------------------------------------------
// The overspeed capture card (Speed Radar presentation rework,
// StarkillerVv's order 2026-10-19: the PC pack's notification,
// the feature named "Speed Radar" — never "Lite"): the game's
// advanced feed notification on the callout card's machinery —
// CHAR_CALL911 icon (the badge-class icon verified in the
// Switch texture census, game_nx/census_update/all_textures.tsv:
// char_call911.ntd, 64x64, in scaleform_generic.rpf — the census
// holds no dedicated badge CHAR texture), title "Speed Radar",
// body = threshold line, the captured speed in red, model,
// colour. Without the messagetext native the same lines fall
// back to the plain ticker under a "Speed Radar" head. The
// colour line appears only when the colour resolved —
// ToolsColourName returns null for an unlisted paint id and
// the shipped rule stands: no guessed colour.
void ToolsPostCaptureCard(uint32_t model, const char* colourName,
                          int32_t speed) {
    ToolsStore* st = g_toolsStore;
    const char* unit = st->radarUnits ? " KPH" : " MPH";
    StrBuf body;
    body.Add("Speed Threshold: ");
    body.Num(st->radarThresh);
    body.Add(unit);
    body.Add("\nCaptured Speed: ~r~");
    body.Num(speed);
    body.Add(unit);
    body.Add("~s~\nModel: ");
    const char* mn = VehicleModelName(model);
    body.Add(mn ? mn : "unlisted");
    if (colourName) {
        body.Add("\nColor: ");
        body.Add(colourName);
    }
    if (g_tn.msgText) {
        HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
        HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(body.buf);
        HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
            "CHAR_CALL911", "CHAR_CALL911", false, 4, "Speed Radar",
            "");
    } else {
        StrBuf flat;
        flat.Add("Speed Radar\n");
        flat.Add(body.buf);
        Notify(flat.buf);
    }
}
// The overspeed capture outcome (the pack's model — no lock),
// shared verbatim by the radar sweep and the speedgun sweep
// (VST-14): beep, the capture card, the vehicle's own 60 s
// blip standing in the capture table, and the preference flag
// moves to it as the newest capture. The card reads the
// vehicle's model at fire time; the model is not stored — it
// was cached in the entry under the CR-03 pre-audit S-2 fix
// for the FLAGGED hint, the hint was removed in the 2026-10-19
// presentation rework, and the dead cache was removed under
// G-12 (2026-10-28).
void ToolsFireCapture(Vehicle veh, int32_t speed, int32_t now) {
    ToolsBeep(true);
    const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    const char* colourName = nullptr;
    if (g_tn.vehColours) {
        int32_t c1 = -1, c2 = -1;
        VEHICLE::GET_VEHICLE_COLOURS(veh, &c1, &c2);
        colourName = ToolsColourName(c1);
    }
    ToolsPostCaptureCard(model, colourName, speed);
    ToolsCaptureAdd(veh, now);
    ++g_toolsLog.overspeeds;
    const Vector3 capPos = ENTITY::GET_ENTITY_COORDS(veh, false);
    CalloutNoteOverspeed(capPos.x, capPos.y);
}
// Active zones: the radar is always Auto (the mode option
// was removed 2026-11-16) — the trap split from the INI
// port: cruiser stopped: front + rear; moving: front +
// left (oncoming).
void ToolsActiveZones(Vehicle cruiser, bool& front, bool& left,
                      bool& rear) {
    front = left = rear = false;
    if (ENTITY::GET_ENTITY_SPEED(cruiser) < 0.5f) {
        front = true;
        rear = true;
    } else {
        front = true;
        left = true;
    }
}
void ToolsRadarSweep(Ped ped, Vehicle cruiser, int32_t now,
                     Vector3 cp) {
    (void)ped;
    g_tools.patrolMps = ENTITY::GET_ENTITY_SPEED(cruiser);
    bool front, left, rear;
    ToolsActiveZones(cruiser, front, left, rear);
    // Zone state cached with the sweep — consumers read state,
    // never entities (the draw path makes no entity calls).
    g_tools.zoneFront = front;
    g_tools.zoneLeft = left;
    g_tools.zoneRear = rear;
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(cruiser);
    const float rx = fw.y, ry = -fw.x; // right vector (stop frame)
    const int32_t units = g_toolsStore->radarUnits;
    // Sampling range = the shared Radius setting (the same
    // stored value bounds the ALPR envelope; read here, at the
    // poll, never per frame).
    const float rangeM = float(g_toolsStore->radarRadius);
    const int32_t total = ToolsEnumerate();
    Vehicle bestVeh = 0;
    int32_t bestSpeed = -1, bestZone = 0;
    float bestMps = 0.0f;
    Vehicle capVeh = 0;
    int32_t capSpeed = -1;
    int32_t walked = 0;
    for (int32_t i = 1; i <= total && walked < 128; ++i) {
        const Vehicle v = Vehicle(g_toolVehBuf[i]);
        if (!v || v == cruiser) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(v)) continue;
        // G-08 (i): the range rejection runs ahead of the
        // walked budget, so out-of-range vehicles no longer
        // consume it; dx/dy are reused by the zone step below.
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
        const float dx = vp.x - cp.x, dy = vp.y - cp.y;
        if (dx * dx + dy * dy > rangeM * rangeM) continue;
        ++walked;
        if (ENTITY::IS_ENTITY_DEAD(v, true)) continue;
        // Emergency vehicles are never radar subjects: skipped
        // here they can be neither the readout target nor a
        // capture candidate, so they never enter the table.
        if (ToolsEmergencyVehicle(v)) continue;
        // A radar target is a driven car (a parked car's zero
        // can never win the sweep anyway).
        if (!VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1, false)) continue;
        const float fwdC = dx * fw.x + dy * fw.y;
        const float latC = dx * rx + dy * ry;
        const int32_t zone = ToolsZoneOf(fwdC, latC);
        if (zone == 1 && !front) continue;
        if (zone == 2 && !left) continue;
        if (zone == 3 && !rear) continue;
        if (zone != 1 && zone != 2 && zone != 3) continue;
        const float mps = ENTITY::GET_ENTITY_SPEED(v);
        const int32_t disp = ToolsSpeedDisp(mps, units);
        if (disp > bestSpeed) {
            bestSpeed = disp;
            bestVeh = v;
            bestZone = zone;
            bestMps = mps;
        }
        // Capture candidate: the fastest speeder NOT already
        // standing captured (the pack fires per vehicle — a
        // second speeder captures while the first's blip lives).
        if (disp > g_toolsStore->radarThresh && disp > capSpeed &&
            !ToolsCapturedLive(v, now)) {
            capVeh = v;
            capSpeed = disp;
        }
    }
    ++g_toolsLog.sweeps;
    g_tools.targetVeh = bestVeh;
    g_tools.targetSpeed = bestVeh ? bestSpeed : 0;
    g_tools.targetZone = bestVeh ? bestZone : 0;
    (void)bestMps;
    // Capture: the fastest speeder not already standing
    // captured fires the shared outcome (ToolsFireCapture).
    if (capVeh) ToolsFireCapture(capVeh, capSpeed, now);
}

// ---------- speedgun (VST-14) ----------------------------------
// The radar sweep's on-foot variant (prep 4). The gate is the
// INVERSE of ToolsContext: on duty, not suspended (the same
// predicate — menu open and a live stop suspend the gun too),
// and ON FOOT. OfficerVehicle is 0 only when the ped is in no
// vehicle at all (its IS_PED_IN_ANY_VEHICLE gate), so entering
// any vehicle — police or civilian — suspends the gun, and
// stepping out resumes it at the next poll.
bool ToolsGunContext(Ped& pedOut) {
    pedOut = 0;
    if (!g_toolsStore || !g_core.onDuty || ToolsSuspended())
        return false;
    Ped ped = 0;
    if (!PlayerReady(ped)) return false;
    if (OfficerVehicle(ped)) return false;
    pedOut = ped;
    return true;
}
// The gun sweep: the target is the NEAREST driven vehicle in
// the aim cone (PC's gun shape — it clocks the car the officer
// is pointing at, not the fastest in a zone), and the capture
// candidate is that same target over the shared Threshold —
// one car at a time, through the radar's own outcome. The
// walked-budget and rejection order mirror the radar sweep
// (the 100 m rejection ahead of the budget, G-08's shape), and
// the emergency/driven exclusions are the radar's own. No
// handheld prop or animation (prep 4's exclusion: none exists
// in source to copy).
void ToolsSpeedgunSweep(Ped ped, int32_t now, Vector3 pp) {
    g_tools.patrolMps = ENTITY::GET_ENTITY_SPEED(ped);
    // The gun has no zones: one cone. The cached zone state
    // reads none-active and the target zone reads 0.
    g_tools.zoneFront = g_tools.zoneLeft = g_tools.zoneRear =
        false;
    const int32_t units = g_toolsStore->radarUnits;
    Vehicle bestVeh = 0;
    float bestD2 = 0.0f;
    int32_t bestSpeed = 0;
    if (g_tn.camCoord && g_tn.camRot) {
        // Aim forward from the gameplay camera's yaw (the
        // pullover placement's ground-frame read,
        // pullover.cpp's StopPlace tick): fx = -sin, fy = cos.
        const Vector3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
        const float yaw = rot.z * 0.017453292f;
        const float fx = -DoorSin(yaw), fy = DoorCos(yaw);
        const int32_t total = ToolsEnumerate();
        int32_t walked = 0;
        for (int32_t i = 1; i <= total && walked < 128; ++i) {
            const Vehicle v = Vehicle(g_toolVehBuf[i]);
            if (!v) continue;
            if (!ENTITY::DOES_ENTITY_EXIST(v)) continue;
            const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
            const float dx = vp.x - pp.x, dy = vp.y - pp.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 > kToolsGunRangeM * kToolsGunRangeM) continue;
            ++walked;
            if (ENTITY::IS_ENTITY_DEAD(v, true)) continue;
            // Emergency vehicles are never gun subjects (the
            // radar sweep's rule, same test).
            if (ToolsEmergencyVehicle(v)) continue;
            if (!VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1, false))
                continue;
            if (!ToolsGunInCone(dx, dy, fx, fy)) continue;
            if (!bestVeh || d2 < bestD2) {
                bestVeh = v;
                bestD2 = d2;
                bestSpeed = ToolsSpeedDisp(
                    ENTITY::GET_ENTITY_SPEED(v), units);
            }
        }
    }
    ++g_toolsLog.sweeps;
    g_tools.targetVeh = bestVeh;
    g_tools.targetSpeed = bestVeh ? bestSpeed : 0;
    g_tools.targetZone = 0;
    // Capture: the gun's target over the shared threshold,
    // unless it already stands captured inside its window.
    if (bestVeh && bestSpeed > g_toolsStore->radarThresh &&
        !ToolsCapturedLive(bestVeh, now))
        ToolsFireCapture(bestVeh, bestSpeed, now);
}

// ---------- ALPR ------------------------------------------------
void ToolsTickerPush(const char* plate, int32_t flag, int32_t quad,
                     int32_t now) {
    ToolsRead& r = g_tools.reads[g_tools.readHead];
    for (int32_t i = 0; i < 15; ++i) {
        r.plate[i] = plate[i];
        if (!plate[i]) break;
    }
    r.plate[15] = '\0';
    r.flag = flag;
    r.quad = quad;
    r.at = now;
    g_tools.readHead = (g_tools.readHead + 1) % 6;
    if (g_tools.readCount < 6) ++g_tools.readCount;
}
bool ToolsPlateRecentlyRead(const char* plate, int32_t now) {
    // The dedupe (optimization restructure): a plate the ALPR
    // read within its window is not re-read or re-rolled. The
    // stamp lives in the vehicle cache itself (VehRec.
    // alprReadAt) — the one-truth store the computer also
    // reads — so the window holds per plate exactly, however
    // much traffic passes in between. (The 6-deep ticker ring
    // this replaces forgot a plate as soon as six newer reads
    // pushed it out, and its 10 s window let a car parked
    // beside the cruiser re-beep every cycle forever.) A
    // record the ALPR never read (stamp 0 — §19 or the
    // computer created it) never dedupes: its first ALPR
    // sighting is a real read.
    const int32_t slot = VehRecFind(plate);
    if (slot < 0) return false;
    const int32_t at = g_vehRecs[slot].alprReadAt;
    return at != 0 && now - at < kToolsAlprDedupeMs;
}
void ToolsAlprScan(Vehicle cruiser, int32_t now, Vector3 cp) {
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(cruiser);
    const float rx = fw.y, ry = -fw.x;
    // Read envelope = the shared Radius setting (the same
    // stored value bounds the radar sweep; read at the scan,
    // never per frame). It was a fixed 45 m until the shared
    // control converged both systems on the radar's 70 m
    // default (amendment, 2026-10-19).
    const float rangeM = float(g_toolsStore->radarRadius);
    // One read per quadrant per cycle: the nearest vehicle in it.
    Vehicle quadVeh[4] = {0, 0, 0, 0};
    float quadD2[4] = {1e30f, 1e30f, 1e30f, 1e30f};
    const int32_t total = ToolsEnumerate();
    int32_t walked = 0;
    for (int32_t i = 1; i <= total && walked < 128; ++i) {
        const Vehicle v = Vehicle(g_toolVehBuf[i]);
        if (!v || v == cruiser) continue;
        if (!ENTITY::DOES_ENTITY_EXIST(v)) continue;
        // G-08 (i): the read-envelope rejection runs ahead of
        // the walked budget; d2 is reused by the quadrant
        // compare below.
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
        const float dx = vp.x - cp.x, dy = vp.y - cp.y;
        const float d2 = dx * dx + dy * dy;
        if (d2 > rangeM * rangeM) continue;
        ++walked;
        if (ENTITY::IS_ENTITY_DEAD(v, true)) continue;
        // Emergency vehicles are never scanned: skipped in the
        // selection walk they do not even hold a quadrant slot
        // against a civilian read behind them.
        if (ToolsEmergencyVehicle(v)) continue;
        const float fwdC = dx * fw.x + dy * fw.y;
        const float latC = dx * rx + dy * ry;
        const int32_t q = ToolsQuadrantOf(fwdC, latC);
        if (d2 < quadD2[q]) {
            quadD2[q] = d2;
            quadVeh[q] = v;
        }
    }
    for (int32_t q = 0; q < 4; ++q) {
        const Vehicle v = quadVeh[q];
        if (!v) continue;
        // S-3 (CR3-RADAR-PREAUDIT): the winners were gated in
        // the walk above, but the plate/model natives run in
        // this second loop — re-check existence at the top of
        // each read iteration first.
        if (!ENTITY::DOES_ENTITY_EXIST(v)) continue;
        // Alert-path guard for records rolled before the
        // exclusion existed: whatever a pre-fix record in the
        // persisted plate store says about an emergency vehicle
        // (his "police car, licence suspended"), this vehicle is
        // never read, rolled or alerted on. The record itself is
        // left in the store untouched — suppression lives here,
        // at the only path that could surface it as an ALPR hit.
        if (ToolsEmergencyVehicle(v)) continue;
        char plate[16];
        if (!VehPlateOf(v, plate, 16) || !plate[0]) continue;
        if (ToolsPlateRecentlyRead(plate, now)) continue;
        const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(v));
        // G-D4: "existed" names THIS car's record (plate +
        // model): a same-plate record for a different model
        // is a different car, so this read creates (and
        // creation-binds) a record of its own below.
        const int32_t existed = VehRecFindFor(plate, model);
        const int32_t slot = VehRecSlotFor(plate, model);
        if (slot < 0) continue;
        // G-D1 creation binding: a record first created by this
        // read for a driven car belongs to its driver, BEFORE
        // the flag roll stamps an owner state — the roll then
        // writes onto a person who can actually be met. An
        // existing record is not rebound here (the stop's
        // binding, with migration, is the rebind point).
        if (existed < 0) VehRecBindSlotVehicleDriver(slot, v, false);
        const int32_t flag = ToolsAlprFlagFor(slot, existed >= 0);
        g_vehRecs[slot].alprReadAt = now; // the dedupe stamp
        ++g_toolsLog.reads;
        // Display only (his order, 2026-11-08): clear reads
        // (flag == 0, the green chip) never enter the ticker —
        // only flagged plates appear on screen. The read still
        // counts, stamps and blips exactly as before.
        if (flag != 0) ToolsTickerPush(plate, flag, q, now);
        ToolsBeep(false); // a read blips, hit or clear
        if (flag == 0) continue;
        ++g_toolsLog.hits;
        // Hit: the INI's 30 s silence gates the ALERT actions
        // (feed, pin, blip, alert tone) — the ticker records the
        // read either way.
        if (now < g_tools.silenceUntil) continue;
        g_tools.silenceUntil = now + 30000;
        ToolsBeep(true);
        StrBuf feed;
        feed.Add("ALPR HIT: ");
        feed.Add(plate);
        feed.Add(" - ");
        feed.Add(ToolsAlprFlagText(flag));
        Notify(feed.buf);
        ToolsClearAlert();
        g_tools.alertPin = true;
        for (int32_t i = 0; i < 15; ++i) {
            g_tools.alertPlate[i] = plate[i];
            if (!plate[i]) break;
        }
        g_tools.alertPlate[15] = '\0';
        g_tools.alertFlag = flag;
        g_tools.alertVeh = v;
        g_tools.alertBlip = ToolsAddBlip(v);
        // The pinned card lives kToolsAlprCardMs from this
        // read (was 60 s — StarkillerVv, 2026-11-14: plate
        // cards took too long to disappear). The blip on the
        // car is engine state, not the card, and keeps its
        // own life.
        g_tools.alertUntil = now + kToolsAlprCardMs;
    }
}

// ---------- widgets ----------------------------------------------
// Persistent panels in the CompuLite design system: drawn every
// frame from standing state (built once, text updated — the PC
// radar's v1.4 lesson), commonmenu gradient when the dictionary
// is loaded, the rect twin when it is not.
bool ToolsTxdReady() {
    if (!g_tools.txdAsked) {
        g_tools.txdAsked = true;
        if (g_cn.reqTxd)
            GRAPHICS::REQUEST_STREAMED_TEXTURE_DICT("commonmenu", false);
    }
    return g_cn.hasTxd && g_cn.drawSprite &&
           GRAPHICS::HAS_STREAMED_TEXTURE_DICT_LOADED("commonmenu");
}
void ToolsPanelRect(float cx, float cy, float w, float h, bool txd) {
    if (txd)
        GRAPHICS::DRAW_SPRITE("commonmenu", "gradient_bgd", cx, cy, w, h,
                              0.0f, 26, 40, 66, 235, false, false);
    else
        GRAPHICS::DRAW_RECT(cx, cy, w, h, 10, 15, 24, 225, false);
}
// The live readout (Speed Radar presentation rework,
// StarkillerVv's order 2026-10-19): the custom panel is GONE —
// the zone chips, the patrol line, the big target number, the
// LIMIT/LOCK sub-line and the FLAGGED hint that hung under the
// panel all die with it. What remains is ONE bottom-centre text
// line (bottom-right until his 2026-10-19 21:53 order moved it
// to the middle of the screen) carrying the poll cache's live
// target speed, red while
// the live target is over threshold (the panel's one glance
// signal, kept). The pack's readme displays "the detected
// vehicle speed" and is silent on the no-target case: the
// sweep zeroes the cache with no target, so the line reads 0 —
// the line standing is the radar-live affordance. The flag
// STATE behind the old hint (lock, 60 s blip, pullover
// preference) is engine and lives on untouched; the capture
// card (ToolsPostCaptureCard) carries the event. Draw cost:
// one DrawTextC = 8 HUD natives, no GRAPHICS, no TXD check —
// the draw path still makes no entity calls.
void ToolsDrawRadarReadout() {
    ToolsStore* st = g_toolsStore;
    const bool over =
        g_tools.targetVeh && g_tools.targetSpeed > st->radarThresh;
    StrBuf line;
    line.Add("Speed Radar: ");
    line.Num(g_tools.targetSpeed);
    line.Add(st->radarUnits ? " KPH" : " MPH");
    DrawTextC(line.buf, 0.5f, 0.943f, 0.45f, over ? 255 : 235,
              over ? 70 : 240, over ? 70 : 245);
}
void ToolsDrawAlpr() {
    const bool txd = ToolsTxdReady();
    const float w = 0.148f, x = 0.992f - w; // right edge stack
    float y = 0.300f;
    // Pinned alert card (a hit, until it expires or is stopped).
    if (g_tools.alertPin) {
        const float h = 0.064f;
        ToolsPanelRect(x + w * 0.5f, y + h * 0.5f, w, h, txd);
        GRAPHICS::DRAW_RECT(x + w * 0.5f, y + 0.006f, w, 0.012f, 200, 50,
                            50, 255, false);
        DrawTextC("ALPR HIT", x + w * 0.5f, y + 0.012f, 0.32f, 255, 120,
                  120);
        DrawTextC(g_tools.alertPlate, x + w * 0.5f, y + 0.032f, 0.40f,
                  255, 255, 255);
        StrBuf fl;
        fl.Add(ToolsAlprFlagText(g_tools.alertFlag));
        // Reason line scale 0.24 -> 0.30 (StarkillerVv's photo
        // order 2026-10-19: "Make alpr hit last row a little
        // bigger so it can be read"). Fit proof with the tree's
        // metrics (kMenuK * MenuTextEm * scale): the longest
        // reason ToolsAlprFlagText can return, "Owner: licence
        // suspended" (11.783 em), renders 0.1202 wide at 0.30
        // against the card's 0.148 — fits with margin (it would
        // fit up to 0.369). The line's top nudges 0.052 -> 0.050
        // so the taller glyphs stay inside the same card box;
        // title/plate lines, box and draw count unchanged.
        DrawTextC(fl.buf, x + w * 0.5f, y + 0.050f, 0.30f, 255, 190,
                  170);
        y += h + 0.008f;
    }
    // The ticker: newest read on top, plate-style cards with a
    // status chip (green clear, amber expired, red hit). A
    // read draws only inside its kToolsAlprCardMs life from
    // the read that pushed it: the ring used to retire a card
    // only when six newer flagged reads evicted it, so in
    // light traffic a card stood forever (StarkillerVv,
    // 2026-11-14). Ages run newest -> oldest down the stack,
    // and an expired read draws nothing and takes no slot.
    const int32_t now = MISC::GET_GAME_TIMER();
    const char* qName[4] = {"FL", "FR", "RL", "RR"};
    for (int32_t n = 0; n < g_tools.readCount; ++n) {
        const int32_t idx =
            (g_tools.readHead + 6 - 1 - n) % 6; // newest first
        const ToolsRead& r = g_tools.reads[idx];
        if (now - r.at >= kToolsAlprCardMs) continue;
        const float h = 0.040f;
        const float cy = y + h * 0.5f;
        GRAPHICS::DRAW_RECT(x + w * 0.5f, cy, w, h, 205, 205, 198, 225,
                            false);
        DrawText(r.plate, x + 0.020f, cy - 0.011f, 0.36f, 18, 18, 20);
        DrawText(qName[r.quad & 3], x + 0.004f, cy - 0.008f, 0.22f, 90,
                 95, 100);
        const bool expired = r.flag == 1 || r.flag == 3;
        GRAPHICS::DRAW_RECT(x + w - 0.011f, cy, 0.014f, h - 0.010f,
                            r.flag == 0 ? 60 : expired ? 225 : 200,
                            r.flag == 0 ? 165 : expired ? 160 : 50,
                            r.flag == 0 ? 85 : expired ? 40 : 50, 255,
                            false);
        y += h + 0.005f;
    }
}

// ---------- poll --------------------------------------------------
// The optimization restructure (StarkillerVv's order
// 2026-10-19: "try to make radar and maybe alpr less resource
// hungry") puts both systems on the Callouts contract: this
// 250 ms timer poll does ALL the world-entity work — the
// context probe, the radar sweep, the ALPR scan schedule —
// and the per-frame tick below keeps only the flag/alert
// housekeeping and draws the readout / ALPR cards from the
// state cached here. Behaviour is unchanged: same modes,
// zones, thresholds and readings, same capture rule (per
// vehicle, 60 s blip), same beep + card + blip outcomes, same
// flag weights.
void ToolsPoll(int32_t now) {
    Ped ped = 0;
    Vehicle cruiser = 0;
    if (!ToolsContext(ped, cruiser)) {
        // Speedgun (VST-14): the cruiser context is dead —
        // the gun's inverse context (on duty, on foot, not
        // suspended) is the one other live shape. Its verdict
        // stands in gunLive: the shared readout draws for the
        // gun only while the gun context itself stands.
        Ped gped = 0;
        if (g_toolsStore->speedgunOn && ToolsGunContext(gped)) {
            g_tools.ctxLive = false;
            g_tools.gunLive = true;
            const Vector3 pp =
                ENTITY::GET_ENTITY_COORDS(gped, false);
            ToolsSpeedgunSweep(gped, now, pp);
            return;
        }
        g_tools.ctxLive = false;
        g_tools.gunLive = false;
        g_tools.targetVeh = 0;
        g_tools.scanPosValid = false;
        return;
    }
    g_tools.ctxLive = true;
    g_tools.gunLive = false;
    const Vector3 cp = ENTITY::GET_ENTITY_COORDS(cruiser, false);
    if (g_toolsStore->radarOn)
        ToolsRadarSweep(ped, cruiser, now, cp);
    if (g_toolsStore->alprOn) {
        // Event-shaped scan (no continuous traffic sweeps): a
        // scan is earned by the context going live, by the
        // cruiser covering 10 m since the last scan (new
        // traffic inside the shared-radius envelope), or by the
        // 15 s backstop (a car that pulls in beside a parked
        // cruiser is still read — just not on a drumbeat).
        // The 2 s floor means no regime enumerates faster
        // than the old fixed cadence did.
        const float dx = cp.x - g_tools.lastScanX;
        const float dy = cp.y - g_tools.lastScanY;
        const bool moved =
            !g_tools.scanPosValid ||
            dx * dx + dy * dy >= kToolsAlprMoveM2;
        const bool due = !g_tools.scanPosValid ||
                         now - g_tools.lastScanAt >=
                             kToolsAlprBackstopMs;
        const bool minOk =
            now - g_tools.lastScanAt >= kToolsAlprMinScanMs;
        if (due || (moved && minOk)) {
            ToolsAlprScan(cruiser, now, cp);
            g_tools.lastScanAt = now;
            g_tools.lastScanX = cp.x;
            g_tools.lastScanY = cp.y;
            g_tools.scanPosValid = true;
        }
    }
}

// ---------- tick --------------------------------------------------
// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): the tools leg — see the tools.h declaration.
// Mirrors ToolsTick's draw gates exactly (the suspend gate
// and the CR-03 test switch included), so the census names
// what actually drew this frame.
int32_t ToolsDrawMask() {
    if (kToolsDrawsOffForCr03Test) return 0;
    if (!g_toolsStore) return 0;
    if ((!g_tools.ctxLive && !g_tools.gunLive) || ToolsSuspended())
        return 0;
    int32_t m = 0;
    if (g_toolsStore->radarOn ||
        (g_toolsStore->speedgunOn && g_tools.gunLive))
        m |= 1;
    if (g_toolsStore->alprOn && g_tools.ctxLive) m |= 2;
    return m;
}
void ToolsTick() {
    ToolsProbeNatives();
    const int32_t now = MISC::GET_GAME_TIMER();
    // Housekeeping runs even while suspended: capture expiry
    // and the stop claiming its own flagged car.
    ToolsCapturePrune(now);
    if (g_tools.flagVeh && StopActive() &&
        g_stop.veh == g_tools.flagVeh)
        ToolsClearFlag(); // the stop's own blip takes over
    if (g_tools.alertPin) {
        if (now > g_tools.alertUntil ||
            (g_tools.alertVeh &&
             !ENTITY::DOES_ENTITY_EXIST(g_tools.alertVeh)))
            ToolsClearAlert();
    }
    // Radius feedback ring: outside its 1 s life this is one
    // timer comparison; inside it, one marker draw per frame at
    // the anchored spot (never following the vehicle, never
    // re-shown without a fresh adjustment). Drawn here — ahead
    // of every suspend gate — because the adjustment happens
    // with the Tools page open. Marker = the tree's ground-ring
    // practice (kMarkerRingType flat ring at z + 0.05, scale =
    // diameter) in the duty marker's low-alpha blue (100).
    if (g_tools.markUntil && now <= g_tools.markUntil &&
        g_sn.drawMarker) {
        const float d = float(g_tools.markRadius) * 2.0f;
        GRAPHICS::DRAW_MARKER(
            kMarkerRingType,
            MakeVec(g_tools.markX, g_tools.markY, g_tools.markZ + 0.05f),
            MakeVec(0.0f, 0.0f, 0.0f), MakeVec(0.0f, 0.0f, 0.0f),
            MakeVec(d, d, 1.0f), 0, 120, 255, 100, false, false,
            kStopMarkerRotOrder, false, nullptr, nullptr, false);
    }
    if (!g_toolsStore) return;
    // The poll runs only while a system is on: with all off
    // the tick's world-entity cost is the housekeeping above
    // and nothing else.
    if (g_toolsStore->radarOn || g_toolsStore->alprOn ||
        g_toolsStore->speedgunOn) {
        if (now >= g_tools.pollAt) {
            g_tools.pollAt = now + kToolsPollMs;
            ToolsPoll(now);
        }
    } else {
        g_tools.ctxLive = false;
        g_tools.gunLive = false;
    }
    // Draw from the poll's cache. The suspend predicate is
    // re-checked here — it reads only subsystem state (no
    // natives), so the draws still vanish the same frame a
    // stop/menu/scene takes the screen, exactly as when the
    // context probe ran per frame. Leaving the cruiser is
    // picked up at the next poll (<= 250 ms), the poll class's
    // accepted latency.
    if ((!g_tools.ctxLive && !g_tools.gunLive) || ToolsSuspended())
        return;
    // CR-03 test switch (see kToolsDrawsOffForCr03Test): the
    // draws are the ONLY thing suppressed in the test build.
    if (kToolsDrawsOffForCr03Test) return;
    // The speedgun shares the radar's readout slot (prep 4,
    // pick A): the same bottom-centre line draws while the gun
    // context stands — gunLive, not merely the setting, so a
    // seated officer sees no frozen gun reading in his car.
    if (g_toolsStore->radarOn ||
        (g_toolsStore->speedgunOn && g_tools.gunLive))
        ToolsDrawRadarReadout();
    // The ALPR cards belong to the cruiser context alone: the
    // gate above also opens for the gun's on-foot context, so
    // the ALPR draw keeps its own ctxLive term — a standing
    // alert card never follows the officer out of the car.
    if (g_toolsStore->alprOn && g_tools.ctxLive) ToolsDrawAlpr();
}

