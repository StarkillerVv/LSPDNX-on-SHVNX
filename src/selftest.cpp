// LSPDNX — Boot self-test (the in-plugin API consumer).
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (self-test section). Step() was an
// in-class member definition; it is defined out-of-line here,
// body verbatim.
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "selftest.h"
#include "custody.h"
#include "duty.h"
#include "doorlock.h"
#include "dls_mem.h"
#include "data_tables.h"
// loadout_tables.h carries statics this TU does not use (kAgencyShort);
// -Werror is uniform across units, so silence that one diagnostic
// for this one include.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "loadout_tables.h"
#pragma GCC diagnostic pop
#include "dutyflow_tables.h"
#include "uniform_tables.h"
#include "tm_tables.h"
#include "dui_tables.h"
#include "compulite_tables.h"
#include "callout_tables.h"
#include "backup_tables.h"
#include "dw_tables.h"
#include "door_models.h"

// ---------- self-test: the in-plugin API consumer -----------------------------
// Phase 0 stages prove the API plumbing (agency queue + event journal +
// persona store). Phase 1 adds a PHASE1 section: generated tables, a
// non-destructive snapshot serialize/parse roundtrip, the v1 getters,
// and the menu state machine. The boot test no longer toggles duty:
// duty changes happen at a locker-room duty point now, so duty
// itself is proven by the hardware test script at a point, not at
// spawn.
//
// The report's boot results are captured into g_testReport when the
// test finishes; WriteSelfTestFile() composes selftest.txt from them
// plus the DLS memory backend's LIVE rows, and Run() overwrites the
// file whenever the backend flags a diagnostics change — the boot
// scan finishes long after the boot test, and stage applications /
// restores are the events worth seeing in the sent-back file. The
// self-test itself never writes to the settings table: its DLS
// memory rows are verify/state reporting only (the backend's
// verify + snapshot machinery runs on real stage application).

TestReport g_testReport;

bool g_testReportReady = false;

// Captured live state for the non-destructive Phase 0 agency and
// citation checks. The values are file-scope because stage 0 captures
// the agency selection, stage 2 captures citations, and the final
// stage 3 guard compares the live state against both captures.
static int32_t g_bootAgency = 0;
static int32_t g_bootSelAgency = 0;
static bool g_bootAgencyExplicit = false;
static uint32_t g_bootPresetModel = 0;
static int32_t g_bootPresetIdx = -1;
static int32_t g_bootLoadoutAgency = -1;
static int32_t g_bootLoadoutIdx = 0;
static bool g_bootAgencyDirty = false;
static bool g_bootAgencyCaptured = false;
static bool g_bootAgencyRestoreOk = false;
static int32_t g_bootCitations = 0;
static bool g_bootCitationsCaptured = false;
static bool g_bootCitationsRestoreOk = false;

// TmSceneSave has no header prototype — it is reached only from
// traffic_manager.cpp's own menu dispatch. The G-01 regression
// in stage 3 calls it directly, so its declaration lives here.
void TmSceneSave();
// Same arrangement for TmSceneLoad, called by the G-03
// regression in stage 3.
void TmSceneLoad();

static void CaptureAgencySelection() {
    g_bootAgency = g_core.agency;
    g_bootSelAgency = g_core.selAgency;
    g_bootAgencyExplicit = g_core.agencyExplicit;
    g_bootPresetModel = g_core.presetModel;
    g_bootPresetIdx = g_core.presetIdx;
    g_bootLoadoutAgency = g_core.loadoutAgency;
    g_bootLoadoutIdx = g_core.loadoutIdx;
    g_bootAgencyDirty = g_core.dirty;
    g_bootAgencyCaptured = true;
}

static bool AgencySelectionMatches(bool includeDirty) {
    return g_bootAgencyCaptured && g_core.agency == g_bootAgency &&
           g_core.selAgency == g_bootSelAgency &&
           g_core.agencyExplicit == g_bootAgencyExplicit &&
           g_core.presetModel == g_bootPresetModel &&
           g_core.presetIdx == g_bootPresetIdx &&
           g_core.loadoutAgency == g_bootLoadoutAgency &&
           g_core.loadoutIdx == g_bootLoadoutIdx &&
           (!includeDirty || g_core.dirty == g_bootAgencyDirty);
}

static void RestoreAgencySelection() {
    if (!g_bootAgencyCaptured) return;
    g_core.agency = g_bootAgency;
    g_core.selAgency = g_bootSelAgency;
    g_core.agencyExplicit = g_bootAgencyExplicit;
    g_core.presetModel = g_bootPresetModel;
    g_core.presetIdx = g_bootPresetIdx;
    g_core.loadoutAgency = g_bootLoadoutAgency;
    g_core.loadoutIdx = g_bootLoadoutIdx;
    g_core.dirty = g_bootAgencyDirty;
}

// PERSONA_SET validation probes (audit P2 regression, stage 3):
// a rejected write returns 0, leaves the field reading back
// exactly as before, and does not touch g_core.dirty; an accepted
// write returns 1 and reads back as written.
static bool PersonaSetRejected(Ped ped, int32_t field, int32_t value,
                               int32_t expectReadBack) {
    const bool dirtyBefore = g_core.dirty;
    const int32_t res = ScriptHook::invoke<int32_t>(
        LxApi::PERSONA_SET, ped, field, value);
    const int32_t got = ScriptHook::invoke<int32_t>(
        LxApi::PERSONA_GET, ped, field);
    return res == 0 && got == expectReadBack && g_core.dirty == dirtyBefore;
}

static bool PersonaSetApplies(Ped ped, int32_t field, int32_t value) {
    return ScriptHook::invoke<int32_t>(LxApi::PERSONA_SET, ped, field,
                                       value) == 1 &&
           ScriptHook::invoke<int32_t>(LxApi::PERSONA_GET, ped, field) ==
               value;
}

void SelfTest::Step() {
        switch (stage) {
            case 0: {
                CaptureAgencySelection();
                stApiVersion =
                    ScriptHook::invoke<int32_t>(LxApi::API_VERSION) == 1 &&
                    getNativeCallStatus() == NativeCall_Ok;
                Check(stApiVersion);
                stSetAgency =
                    ScriptHook::invoke<int32_t>(LxApi::SET_AGENCY, 2) == 1;
                Check(stSetAgency);
                stage = 1;
                break;
            }
            case 1: {
                const bool onDuty =
                    ScriptHook::invoke<int32_t>(LxApi::IS_ON_DUTY) != 0;
                if (onDuty) {
                    // Selection is off-duty only: correctly ignored here.
                    const int32_t gotA =
                        ScriptHook::invoke<int32_t>(LxApi::GET_AGENCY);
                    stAgencyVal = gotA;
                    stGetAgency = gotA == g_core.agency;
                    Check(stGetAgency);
                    stAgencyEvent = -1; // scan not run on this branch
                    // The queued selection is ignored on duty, so no
                    // restore is needed; record that the selection
                    // data still equals the stage 0 capture.
                    g_bootAgencyRestoreOk = AgencySelectionMatches(false);
                } else {
                    const int32_t gotA =
                        ScriptHook::invoke<int32_t>(LxApi::GET_AGENCY);
                    stAgencyVal = gotA;
                    stGetAgency = gotA == 2;
                    Check(stGetAgency);
                    bool sawAgencyEvent = false;
                    const int32_t n =
                        ScriptHook::invoke<int32_t>(LxApi::EVENT_COUNT);
                    // EVENT_COUNT is the LIFETIME total — restored
                    // from the persisted state at boot — and
                    // EVENT_GET reads absolute indices, of which
                    // only the last 32 sit in the ring's window.
                    // The scan walks that window; scanning 0..31
                    // instead made this check unpassable once the
                    // lifetime total passed 32 (the deterministic
                    // failed=1 of 2026-10-18, section 21.8) — a
                    // wrong expectation in the test, not a
                    // behaviour bug: the event was always pushed.
                    const int32_t first = n > 32 ? n - 32 : 0;
                    for (int32_t i = first; i < n; ++i)
                        if (ScriptHook::invoke<int32_t>(
                                LxApi::EVENT_GET, i,
                                int32_t(LxApi::EP_TYPE)) ==
                            LxApi::EV_AGENCY_CHANGED)
                            sawAgencyEvent = true;
                    stAgencyEvent = sawAgencyEvent ? 1 : 0;
                    Check(sawAgencyEvent);
                    // The GET_AGENCY == 2 and event assertions above
                    // are the last dependents on the stage 0 test
                    // value. Restore the captured selection directly
                    // (not through SET_AGENCY, so no second event is
                    // pushed), including the prior dirty flag.
                    RestoreAgencySelection();
                    g_bootAgencyRestoreOk = AgencySelectionMatches(true);
                }
                Ped ped = 0;
                if (PlayerReady(ped)) {
                    personaSlot =
                        ScriptHook::invoke<int32_t>(LxApi::PERSONA_ENSURE, ped);
                    stEnsureSlot = personaSlot;
                    stEnsure = personaSlot >= 0;
                    Check(stEnsure);
                } else {
                    stEnsure = false;
                    Check(false);
                }
                stage = 2;
                break;
            }
            case 2: {
                Ped ped = 0;
                if (!PlayerReady(ped)) break;
                const int32_t ready = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_GET, ped, int32_t(LxApi::PF_READY));
                if (ready != 1) break; // tick hasn't generated yet; retry
                const int32_t lic = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_GET, ped, int32_t(LxApi::PF_LICENSE));
                stLicenseVal = lic;
                stLicense = lic >= 2 && lic <= 4;
                Check(stLicense);
                // Citations round-trip: capture the player's real
                // value first, exercise SET/GET with 3, then put the
                // captured value back and read it back. The restore
                // sets dirty through PERSONA_SET, so restore the
                // dirty flag captured here once the value is proven
                // back in place.
                const bool citesDirty = g_core.dirty;
                g_bootCitations = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_GET, ped,
                    int32_t(LxApi::PF_CITATIONS));
                g_bootCitationsCaptured = true;
                stSetCites = ScriptHook::invoke<int32_t>(
                                 LxApi::PERSONA_SET, ped,
                                 int32_t(LxApi::PF_CITATIONS), 3) == 1;
                Check(stSetCites);
                stGetCites =
                    ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_GET, ped,
                        int32_t(LxApi::PF_CITATIONS)) == 3;
                Check(stGetCites);
                const bool citesRestored =
                    ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_SET, ped,
                        int32_t(LxApi::PF_CITATIONS), g_bootCitations) == 1;
                const int32_t citesReadBack = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_GET, ped,
                    int32_t(LxApi::PF_CITATIONS));
                g_bootCitationsRestoreOk =
                    citesRestored && citesReadBack == g_bootCitations;
                if (g_bootCitationsRestoreOk) g_core.dirty = citesDirty;
                // Persona hookup (section 16), diagnostic only —
                // deliberately NOT a counted check: the pullable
                // flag round-trips through the dedicated setter
                // (which returns the previous value) and the field
                // read, and is restored to the default (pullable)
                // before the test moves on. The boot report's
                // PHASE3 persona line carries the verdict.
                const int32_t pullPrev1 = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_SET_PULLABLE, ped, 0);
                const int32_t pullRead = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_GET, ped,
                    int32_t(LxApi::PF_PULLABLE));
                const int32_t pullPrev2 = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_SET_PULLABLE, ped, 1);
                personaPullOk =
                    pullPrev1 == 1 && pullRead == 0 && pullPrev2 == 0;
                stage = 3;
                break;
            }
            case 3: {
                Ped ped = 0;
                if (!PlayerReady(ped)) break;
                // Generated tables: 16 agencies all with loadouts, 30
                // loadouts total, 11 stations, 5 inventories.
                bool agenciesOk = true;
                int32_t totalLoadouts = 0;
                for (int i = 0; i < 16; ++i) {
                    if (kAgencyLoadouts[i].count <= 0) agenciesOk = false;
                    totalLoadouts += kAgencyLoadouts[i].count;
                }
                Check1(agenciesOk && totalLoadouts == 30);
                Check1(int32_t(sizeof(kStations) / sizeof(kStations[0])) ==
                       11);
                Check1(kInventoryCount == 5);
                // API v1 getters agree with core state.
                Check1(ScriptHook::invoke<int32_t>(LxApi::GET_LOADOUT) ==
                       g_core.loadoutIdx);
                const int32_t ss =
                    ScriptHook::invoke<int32_t>(LxApi::GET_SNAPSHOT_STATE);
                Check1(ss >= 0 && ss <= 2);
                // Menu state machine initialized: the duty flow
                // page holds its 4 rows, cursor in range, and the
                // family map is the current shape (0 = the Police
                // Locker, family 4, page 9 retired; 1 + 10 = the main menu; 3 = stop
                // management alone; 11/12 = the Traffic Stop
                // menu, section 25; 7 = retired, in no menu;
                // 25..28 = retired (the EUP locker pages,
                // parked 2026-10-21), pinned out of every
                // menu by the terms at the check's tail).
                // Page 14's wiring is asserted by its family
                // term below, NOT by MenuPageInMenu(14): that
                // function's answer is CustodyPageAvailable()
                // behind a current-page family gate — live
                // context that is false by design at boot, so
                // the term could never pass a boot self-test
                // (it failed on hardware 2026-10-19 while the
                // menu itself was healthy; the shape it meant
                // to pin is the family term + row count).
                // The locker term pins the OFF-duty frame (10
                // rows): a boot test always runs off duty, so
                // the previous == 4 — the ON-duty frame's count
                // — could never pass here either (the outfit
                // build's hardware self-test shows PHASE1 menu
                // rows=4 FAIL). The on-duty frame's 2 rows are
                // exercised on hardware (Status / Go Off Duty).
                const bool menuOk = kMenuPageCount == 25 &&
                                    kMenuRows == 4 && g_menu.row >= 0 &&
                                    g_menu.row < kMenuRows &&
                                    MenuFamilyOf(0) == 4 &&
                                    !MenuPageInMenu(9) &&
                                    LockerMenuRowCount() == 10 &&
                                    MenuFamilyOf(1) == 0 &&
                                    MenuFamilyOf(10) == 0 &&
                                    MenuFamilyOf(13) == 0 &&
                                    MenuFamilyOf(3) == 1 &&
                                    MenuFamilyOf(11) == 5 &&
                                    MenuFamilyOf(12) == 5 &&
                                    MenuFamilyOf(14) == 2 &&
                                    MenuFamilyOf(22) == 8 &&
                                    !MenuPageInMenu(22) &&
                                    DispatchMenuRowCount() == 6 &&
                                    CalloutMgrMenuRowCount() ==
                                        kMenuMaxDisplayRows &&
                                    !MenuPageInMenu(7) &&
                                    !MenuPageInMenu(1) &&
                                    ToolsMenuRowCount() == 10 &&
                                    TrafficStopMenuRowCount() == 9 &&
                                    MenuFamilyOf(23) == 5 &&
                                    TrafficStopInfoRowCount() == 7 &&
                                    PulloverMenuRowCount() == 10 &&
                                    CustodyMenuRowCount() == 9 &&
                                    PedMenuRowCount() == 7 &&
                                    MenuFamilyOf(24) == 2 &&
                                    PedInfoRowCount() == 7 &&
                                    !MenuPageInMenu(25) &&
                                    !MenuPageInMenu(26) &&
                                    !MenuPageInMenu(27) &&
                                    !MenuPageInMenu(28);
                Check1(menuOk);
                // Non-destructive snapshot roundtrip: capture, serialize,
                // re-parse, verify — nothing is applied to the player.
                CivSnapshot a, b;
                uint32_t w[kSnapWords]{};
                CaptureSnapshot(ped, a);
                // Face pairing token (EUP Stage 2): a token set
                // in memory must survive the serialize/parse
                // roundtrip at word 121 exactly.
                a.faceToken = 0x12345678u;
                SerializeSnapshot(a, w);
                ParseSnapshot(w, b);
                const bool faceTokenOk = b.faceToken == a.faceToken &&
                                         w[121] == 0x12345678u;
                const bool modelOk = b.valid && a.model == b.model;
                bool compOk = true;
                int32_t compChecked = 0;
                for (int c = 0; c < kSnapComps; ++c) {
                    ++compChecked;
                    for (int k = 0; k < 3; ++k)
                        if (a.comp[c][k] != b.comp[c][k]) compOk = false;
                }
                for (int i = 0; i < kSnapProps; ++i)
                    for (int k = 0; k < 2; ++k)
                        if (a.prop[i][k] != b.prop[i][k]) compOk = false;
                bool weaponOk = a.weaponCount == b.weaponCount;
                if (weaponOk)
                    for (int32_t wi = 0; wi < a.weaponCount; ++wi)
                        if (a.weaponHash[wi] != b.weaponHash[wi] ||
                            a.weaponAmmo[wi] != b.weaponAmmo[wi])
                            weaponOk = false;
                const bool healthOk = a.health == b.health &&
                                      a.armour == b.armour &&
                                      a.maxHealth == b.maxHealth;
                Check1(modelOk);
                Check1(compOk && compChecked == kSnapComps);
                Check1(weaponOk);
                Check1(healthOk);
                Check1(faceTokenOk);
                const bool snapOk = modelOk && compOk && weaponOk &&
                                    healthOk && faceTokenOk;
                // Phase 2: DLS is the only lighting system. The embedded
                // police config carries the Stanier's real carcols
                // table (20 lights, siren setting 13) and the DLS
                // template's exact stage items; the DLS XML parser
                // handles a PC-style config (comma id lists, special
                // ids, a dormant TA mode, an Audio section); the
                // embedded default resolves for sheriff; and the garage
                // table is sane (9 of 11 stations carry a garage or a
                // spawn position; beaverRanger/prison carry neither).
                DlsCfg embPolice;
                const DlsFleetModel* policeFm = DlsFleetFor("police");
                if (policeFm) BuildEmbeddedDls(*policeFm, embPolice);
                Check2(embPolice.valid && embPolice.lightCount == 20);
                Check2(embPolice.stages[1].itemCount == 8 &&
                       embPolice.stages[1].items[0].id == 2 &&
                       embPolice.stages[1].items[0].seq == kDlsSeqAltA);
                // Headlight independence: embedded Stage 3 is a pure
                // apply-default handover carrying ZERO items (the
                // template's four head/tail wig-wag items were removed
                // 2026-10-18; before this check read itemCount == 4).
                Check2(embPolice.stages[3].applyDefaultSiren &&
                       embPolice.stages[3].itemCount == 0);
                static const char kDlsTestXml[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Audio><AudioModes /></Audio>"
                    "<Modes>"
                    "<Mode name=\"Stage 1\"><Sequences>"
                    "<Item id=\"11,12\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 3\" "
                    "apply_default_siren_settings=\"true\"><Sequences>"
                    "<Item id=\"leftHeadLight\" "
                    "sequence=\"11001100110011001100110011001100\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"TA Left\"><Sequences>"
                    "<Item id=\"11\" "
                    "sequence=\"10001000100010001000100010001000\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls;
                const bool dlsParseOk =
                    ParseDlsText(kDlsTestXml, sizeof(kDlsTestXml) - 1,
                                 "police", parsedDls);
                Check2(dlsParseOk && parsedDls.stages[1].itemCount == 2);
                // Stage 3 is RESERVED = stock (§1 final model,
                // 2026-10-24): this fixture's Stage 3 mode carries
                // a leftHeadLight item, and NONE of it lands — the
                // slot is the canonical stock mode (apply-default,
                // zero items). Before this rule the check read
                // itemCount == 1 with items[0].kind == kDlsHeadL.
                Check2(parsedDls.stages[3].applyDefaultSiren &&
                       parsedDls.stages[3].itemCount == 0 &&
                       parsedDls.stages[3].present);
                // Dormant = TA Left + the ignored Stage 3 content
                // (counted so the drop stays visible; was 1 when
                // Stage 3 content still parsed).
                Check2(parsedDls.dormantModes == 2 && parsedDls.hasAudio);
                // Cycle derivation + handover placement: this sample's
                // Stages group walks Stage 2 FIRST, and its Stage 1 is
                // a sequences-free default-siren mode (the minimal
                // real-world config shape). Slots follow the parsed
                // stage NUMBER (stages[stage], LIVELIGHTS-STAGE-PREP
                // §1 — before this build the slots followed the
                // declared group's position); the declared group is
                // authoritative for which modes land, while the
                // walk order is the fixed 0-1-2-3 for every config
                // (his ruling, 2026-10-24), pinned separately below.
                static const char kDlsTestXml2[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 2\"><Sequences>"
                    "<Item id=\"7\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\" "
                    "apply_default_siren_settings=\"true\" />"
                    "</Modes>"
                    "<ControlGroups>"
                    "<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\">"
                    "<Modes><Mode>Stage 2</Mode><Mode>Stage 1</Mode>"
                    "</Modes></ControlGroup></ControlGroups>"
                    "</Model></DLS>";
                DlsCfg parsedDls2;
                const bool dlsParse2Ok =
                    ParseDlsText(kDlsTestXml2, sizeof(kDlsTestXml2) - 1,
                                 "police", parsedDls2);
                Check2(dlsParse2Ok && parsedDls2.stages[2].itemCount == 1 &&
                       parsedDls2.stages[2].items[0].id == 7);
                Check2(parsedDls2.stages[1].applyDefaultSiren &&
                       parsedDls2.stages[1].present &&
                       parsedDls2.stages[1].itemCount == 0);
                Check2(parsedDls2.dormantModes == 0);
                // Four-stage model + extension attributes
                // (LIVELIGHTS-STAGE-PREP §§1/2/4/5/8): this fixture
                // mirrors the FORMAT of his dls-stage0 set — a
                // Stage 0 mode and a 4-entry Stages group listing
                // Stage 0 first — with Stage 1 carrying the new
                // siren/bpm/tails attributes. (The dls-stage0 files
                // themselves are drafts; the FORMAT is the fixture,
                // not their final content.) siren= is parsed data
                // only this build — the Siren=Off runtime function
                // is held pending the Livelights v9 silent-burn
                // verdict; the verdict landing releases the build.
                static const char kDlsTestXml3[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 0\"><Sequences>"
                    "<Item id=\"5\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\" siren=\"off\" "
                    "bpm=\"3520\" tails=\"off\"><Sequences>"
                    "<Item id=\"6\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\"><Sequences>"
                    "<Item id=\"7\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 3\" "
                    "apply_default_siren_settings=\"true\" />"
                    "</Modes>"
                    "<ControlGroups>"
                    "<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\">"
                    "<Modes><Mode>Stage 0</Mode><Mode>Stage 1</Mode>"
                    "<Mode>Stage 2</Mode><Mode>Stage 3</Mode>"
                    "</Modes></ControlGroup></ControlGroups>"
                    "</Model></DLS>";
                DlsCfg parsedDls3;
                const bool dlsParse3Ok =
                    ParseDlsText(kDlsTestXml3, sizeof(kDlsTestXml3) - 1,
                                 "police", parsedDls3);
                Check2(dlsParse3Ok && parsedDls3.stages[0].present &&
                       parsedDls3.stages[1].present &&
                       parsedDls3.stages[2].present &&
                       parsedDls3.stages[3].present);
                Check2(parsedDls3.stages[1].siren == 1 &&
                       parsedDls3.stages[1].bpm == 3520 &&
                       parsedDls3.stages[1].tails == 1);
                Check2(parsedDls3.stages[2].siren == 0 &&
                       parsedDls3.stages[2].bpm == 0 &&
                       parsedDls3.stages[2].tails == 0);
                Check2(parsedDls3.stages[3].applyDefaultSiren);
                // Even an apply-default-only Stage 3 mode goes
                // through the ignore: its (empty) content counts
                // dormant, its registration comes from the group
                // entry below — slot canonical either way.
                Check2(parsedDls3.dormantModes == 1);
                Check2(parsedDls3.cycleLen == 4 &&
                       parsedDls3.cycleStage[0] == 0 &&
                       parsedDls3.cycleStage[1] == 1 &&
                       parsedDls3.cycleStage[2] == 2 &&
                       parsedDls3.cycleStage[3] == 3);
                // The cycle is the fixed 0-1-2-3 for every
                // config (his ruling, 2026-10-24 — all four
                // stages always staged, no Off in the cycle):
                // the forward walk wraps 3 -> 0 back to the
                // start, and the sentinel enters at 0 forward /
                // 3 back — the only from-outside entry left.
                Check2(DlsStageStep(&parsedDls3, kDlsStageOff, 1) == 0 &&
                       DlsStageStep(&parsedDls3, 0, 1) == 1 &&
                       DlsStageStep(&parsedDls3, 1, 1) == 2 &&
                       DlsStageStep(&parsedDls3, 2, 1) == 3 &&
                       DlsStageStep(&parsedDls3, 3, 1) == 0 &&
                       DlsStageStep(&parsedDls3, kDlsStageOff, -1) == 3);
                Check2(DlsStageStep(&parsedDls3, 0, -1) == 3 &&
                       DlsStageStep(&parsedDls3, 3, -1) == 2 &&
                       DlsStageStep(&parsedDls3, 2, -1) == 1 &&
                       DlsStageStep(&parsedDls3, 1, -1) == 0);
                // parsedDls2's group declares [Stage 2, Stage 1]
                // — that order governed the walk before this
                // build; now the cycle is the fixed {0,1,2,3}
                // and the walk is numeric like every config's.
                // (The group still decided which modes landed:
                // stages 1-2 above.)
                Check2(parsedDls2.cycleLen == 4 &&
                       parsedDls2.cycleStage[0] == 0 &&
                       parsedDls2.cycleStage[1] == 1 &&
                       parsedDls2.cycleStage[2] == 2 &&
                       parsedDls2.cycleStage[3] == 3 &&
                       DlsStageStep(&parsedDls2, kDlsStageOff, 1) == 0 &&
                       DlsStageStep(&parsedDls2, 2, 1) == 3 &&
                       DlsStageStep(&parsedDls2, 1, 1) == 2);
                // The full walk on a two-mode file, both
                // directions: every stage number is in the
                // cycle now — there is no outside stage left to
                // enter from.
                Check2(DlsStageStep(&parsedDls2, 0, 1) == 1 &&
                       DlsStageStep(&parsedDls2, 3, 1) == 0 &&
                       DlsStageStep(&parsedDls2, 0, -1) == 3 &&
                       DlsStageStep(&parsedDls2, 3, -1) == 2 &&
                       DlsStageStep(&parsedDls2, 2, -1) == 1 &&
                       DlsStageStep(&parsedDls2, 1, -1) == 0);
                Check2(parsedDls.cycleLen == 4 &&
                       parsedDls.cycleStage[0] == 0 &&
                       parsedDls.cycleStage[1] == 1 &&
                       parsedDls.cycleStage[2] == 2 &&
                       parsedDls.cycleStage[3] == 3);
                // Undefined = stock (generalized §1
                // canonicalization): parsedDls2 defines stages
                // 1-2 only, so its stage 0 slot is the canonical
                // stock mode, field for field equal to its
                // Stage 3 slot; fixture 1's undefined stage 2
                // reads the same.
                Check2(parsedDls2.stages[0].present &&
                       parsedDls2.stages[0].applyDefaultSiren &&
                       parsedDls2.stages[0].itemCount == 0 &&
                       parsedDls2.stages[0].bpm ==
                           parsedDls2.stages[3].bpm &&
                       parsedDls2.stages[0].tails ==
                           parsedDls2.stages[3].tails &&
                       parsedDls2.stages[0].siren ==
                           parsedDls2.stages[3].siren &&
                       parsedDls.stages[2].applyDefaultSiren &&
                       parsedDls.stages[2].itemCount == 0);
                // Stage 3 ignore rule, loaded fixture (§1 final
                // model): a Stage 3 mode carrying EVERYTHING —
                // siren/bpm/tails attributes, sequence items, a
                // head item, no apply-default flag — loses all of
                // it; stages 0-2 keep their counts; stage 3 still
                // cycles via its group entry; and the parsed slot
                // equals the embedded builder's slot field for
                // field (one stock representation, both producers).
                static const char kDlsTestXml4[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 0\"><Sequences>"
                    "<Item id=\"5\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\"><Sequences>"
                    "<Item id=\"6\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\"><Sequences>"
                    "<Item id=\"7\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 3\" siren=\"off\" "
                    "bpm=\"9999\" tails=\"off\"><Sequences>"
                    "<Item id=\"9\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"leftHeadLight\" "
                    "sequence=\"11001100110011001100110011001100\" />"
                    "</Sequences></Mode>"
                    "</Modes>"
                    "<ControlGroups>"
                    "<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\">"
                    "<Modes><Mode>Stage 0</Mode><Mode>Stage 1</Mode>"
                    "<Mode>Stage 2</Mode><Mode>Stage 3</Mode>"
                    "</Modes></ControlGroup></ControlGroups>"
                    "</Model></DLS>";
                DlsCfg parsedDls4;
                const bool dlsParse4Ok =
                    ParseDlsText(kDlsTestXml4, sizeof(kDlsTestXml4) - 1,
                                 "police", parsedDls4);
                Check2(dlsParse4Ok && parsedDls4.stages[0].itemCount == 1 &&
                       parsedDls4.stages[1].itemCount == 1 &&
                       parsedDls4.stages[2].itemCount == 1);
                Check2(parsedDls4.stages[3].present &&
                       parsedDls4.stages[3].applyDefaultSiren &&
                       parsedDls4.stages[3].itemCount == 0 &&
                       parsedDls4.stages[3].bpm == 0 &&
                       parsedDls4.stages[3].tails == 0 &&
                       parsedDls4.stages[3].siren == 0);
                Check2(parsedDls4.cycleLen == 4 &&
                       parsedDls4.cycleStage[3] == 3 &&
                       DlsStageStep(&parsedDls4, 2, 1) == 3);
                Check2(parsedDls4.dormantModes == 1);
                Check2(parsedDls4.stages[3].present ==
                           embPolice.stages[3].present &&
                       parsedDls4.stages[3].applyDefaultSiren ==
                           embPolice.stages[3].applyDefaultSiren &&
                       parsedDls4.stages[3].itemCount ==
                           embPolice.stages[3].itemCount &&
                       parsedDls4.stages[3].bpm ==
                           embPolice.stages[3].bpm &&
                       parsedDls4.stages[3].tails ==
                           embPolice.stages[3].tails &&
                       parsedDls4.stages[3].siren ==
                           embPolice.stages[3].siren);
                // A config defining ONLY Stage 1 (no Stages
                // group): the fixed cycle still walks all four
                // stages, and the undefined stages 0/2 stand as
                // stock beside the reserved Stage 3 — the parser
                // synthesizes no copies of Stage 1.
                static const char kDlsTestXml5[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\"><Sequences>"
                    "<Item id=\"6\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls5;
                const bool dlsParse5Ok =
                    ParseDlsText(kDlsTestXml5, sizeof(kDlsTestXml5) - 1,
                                 "police", parsedDls5);
                Check2(dlsParse5Ok && parsedDls5.stages[1].present &&
                       parsedDls5.stages[1].itemCount == 1);
                Check2(parsedDls5.stages[0].present &&
                       parsedDls5.stages[0].applyDefaultSiren &&
                       parsedDls5.stages[0].itemCount == 0 &&
                       parsedDls5.stages[2].present &&
                       parsedDls5.stages[2].applyDefaultSiren &&
                       parsedDls5.stages[2].itemCount == 0 &&
                       parsedDls5.stages[3].applyDefaultSiren);
                Check2(DlsStageStep(&parsedDls5, 0, 1) == 1 &&
                       DlsStageStep(&parsedDls5, 1, 1) == 2 &&
                       DlsStageStep(&parsedDls5, 2, 1) == 3 &&
                       DlsStageStep(&parsedDls5, 3, 1) == 0 &&
                       DlsStageStep(&parsedDls5, kDlsStageOff, 1) == 0 &&
                       DlsStageStep(&parsedDls5, kDlsStageOff, -1) == 3);
                // The Livelights v22 contract (2026-10-25): his
                // FINAL Stanier/sheriff configs — the files in
                // docs/final-configs/, exported by Livelights v22
                // and declared final — embedded verbatim below as
                // the fixture corpus. They exercise steadyon /
                // steady / steadyf and siren="off" on Stages 0-1
                // and seven authored phases (one in Stage 0, six
                // in Stage 1); brightness / boost ride the
                // synthetic fixtures further down (the finals
                // carry neither — the contract accepts both). A
                // legacy file (fixture 5, above) carries none of
                // the new fields: every one reads unset.
                Check2(parsedDls5.stages[1].steadySet == 0 &&
                       !parsedDls5.stages[1].steadyOn &&
                       !parsedDls5.stages[1].steadyNamed &&
                       parsedDls5.stages[1].steadyF18 == 2.0f &&
                       parsedDls5.stages[1].brightness == -1 &&
                       !parsedDls5.stages[1].boost &&
                       parsedDls5.stages[1].items[0].phase == -1 &&
                       embPolice.stages[0].steadySet == 0 &&
                       embPolice.stages[0].brightness == -1 &&
                       !embPolice.stages[0].boost);
                static const char kDlsFinalXml[] =
                    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                    "<!-- DLSv2 VEHICLE CONFIGURATION FILE - exported by livelights (Switch siren editor) from siren setting 13 \"police dual lightbar\"; the working copy's three config stage slots (Stage 0-2) are emitted as edited (identical unless a config was loaded and its stages diverged); Stage 3 is the vehicle's stock setting and is never emitted as a mode; each stage's own Steadylights set is emitted all-ones in that stage only; non-Auto head/tail channels are emitted as per-stage sequence items; a stage with Siren Off carries siren=\"off\" and a stage with an authored BPM carries bpm=\"N\" on its mode tag; a light with an authored phase carries phase=\"...\" on its Item; a stage's steady master and set carry steadyon=/steady=, its steady recipe float steadyf=, its brightness brightness=\"N\" (hundredths) and its BPM boost boost=\"3520\" on the same tag -->\n"
                    "<Model vehicles=\"police\">\n"
                    "\t<Modes>\n"
                    "\t\t<Mode name=\"Stage 0\" siren=\"off\" steadyon=\"1\" steady=\"1,2,5,9,10,11,14\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.11\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 1\" siren=\"off\" steadyon=\"1\" steady=\"1,9,10,11\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\" phase=\"3.21\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"10101010101010101010101010101010\" phase=\"3.22\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\" phase=\"0.26\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\" phase=\"5.98\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t</Modes>\n"
                    "\t<ControlGroups>\n"
                    "\t\t<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\" rev_cycle=\"REVERSE_CYCLE_STAGES\" toggle=\"TOGGLE_STAGES\">\n"
                    "\t\t\t<Modes>\n"
                    "\t\t\t\t<Mode>Stage 0</Mode>\n"
                    "\t\t\t\t<Mode>Stage 1</Mode>\n"
                    "\t\t\t\t<Mode>Stage 2</Mode>\n"
                    "\t\t\t\t<Mode>Stage 3</Mode>\n"
                    "\t\t\t</Modes>\n"
                    "\t\t</ControlGroup>\n"
                    "\t</ControlGroups>\n"
                    "</Model>\n"
                    "";
                static const char kDlsFinalXmlSheriff[] =
                    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                    "<!-- DLSv2 VEHICLE CONFIGURATION FILE - exported by livelights (Switch siren editor) from siren setting 13 \"police dual lightbar\"; the working copy's three config stage slots (Stage 0-2) are emitted as edited (identical unless a config was loaded and its stages diverged); Stage 3 is the vehicle's stock setting and is never emitted as a mode; each stage's own Steadylights set is emitted all-ones in that stage only; non-Auto head/tail channels are emitted as per-stage sequence items; a stage with Siren Off carries siren=\"off\" and a stage with an authored BPM carries bpm=\"N\" on its mode tag; a light with an authored phase carries phase=\"...\" on its Item; a stage's steady master and set carry steadyon=/steady=, its steady recipe float steadyf=, its brightness brightness=\"N\" (hundredths) and its BPM boost boost=\"3520\" on the same tag -->\n"
                    "<Model vehicles=\"sheriff\">\n"
                    "\t<Modes>\n"
                    "\t\t<Mode name=\"Stage 0\" siren=\"off\" steadyon=\"1\" steady=\"1,2,5,9,10,11,14\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.11\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 1\" siren=\"off\" steadyon=\"1\" steady=\"1,9,10,11\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\" phase=\"3.21\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"10101010101010101010101010101010\" phase=\"3.22\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\" phase=\"0.26\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\" phase=\"5.98\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t</Modes>\n"
                    "\t<ControlGroups>\n"
                    "\t\t<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\" rev_cycle=\"REVERSE_CYCLE_STAGES\" toggle=\"TOGGLE_STAGES\">\n"
                    "\t\t\t<Modes>\n"
                    "\t\t\t\t<Mode>Stage 0</Mode>\n"
                    "\t\t\t\t<Mode>Stage 1</Mode>\n"
                    "\t\t\t\t<Mode>Stage 2</Mode>\n"
                    "\t\t\t\t<Mode>Stage 3</Mode>\n"
                    "\t\t\t</Modes>\n"
                    "\t\t</ControlGroup>\n"
                    "\t</ControlGroups>\n"
                    "</Model>\n"
                    "";
                DlsCfg finPolice;
                const bool finPoliceOk =
                    ParseDlsText(kDlsFinalXml, sizeof(kDlsFinalXml) - 1,
                                 "police", finPolice);
                const uint32_t kFinSet0 =
                    (1u << 0) | (1u << 1) | (1u << 4) | (1u << 8) |
                    (1u << 9) | (1u << 10) | (1u << 13);
                const uint32_t kFinSet1 =
                    (1u << 0) | (1u << 8) | (1u << 9) | (1u << 10);
                Check2(finPoliceOk && finPolice.stages[0].present &&
                       finPolice.stages[0].siren == 1 &&
                       finPolice.stages[0].steadyOn &&
                       finPolice.stages[0].steadySet == kFinSet0 &&
                       finPolice.stages[0].steadyF18 == 2.0f &&
                       finPolice.stages[0].brightness == -1 &&
                       !finPolice.stages[0].boost &&
                       finPolice.stages[0].itemCount == 24);
                Check2(finPolice.stages[1].present &&
                       finPolice.stages[1].siren == 1 &&
                       finPolice.stages[1].steadyOn &&
                       finPolice.stages[1].steadySet == kFinSet1 &&
                       finPolice.stages[1].steadyF18 == 2.0f &&
                       finPolice.stages[1].itemCount == 24 &&
                       finPolice.stages[2].present &&
                       finPolice.stages[2].itemCount == 20 &&
                       finPolice.stages[2].siren == 0 &&
                       finPolice.stages[2].steadySet == 0 &&
                       !finPolice.stages[2].steadyOn &&
                       finPolice.stages[2].brightness == -1 &&
                       !finPolice.stages[2].boost &&
                       finPolice.stages[3].applyDefaultSiren &&
                       finPolice.stages[3].steadySet == 0 &&
                       finPolice.stages[3].brightness == -1);
                // All seven authored phases, field for field:
                // Stage 0 light 14 = 3.11; Stage 1 lights
                // 2/3/7/8/11/14 = 3.21/3.22/0.26/5.98/3.14/3.14.
                const bool finPhasesOk =
                    DlsTestItemPhase(finPolice.stages[0], 14) == 311 &&
                    DlsTestPhaseCount(finPolice.stages[0]) == 1 &&
                    DlsTestItemPhase(finPolice.stages[1], 2) == 321 &&
                    DlsTestItemPhase(finPolice.stages[1], 3) == 322 &&
                    DlsTestItemPhase(finPolice.stages[1], 7) == 26 &&
                    DlsTestItemPhase(finPolice.stages[1], 8) == 598 &&
                    DlsTestItemPhase(finPolice.stages[1], 11) == 314 &&
                    DlsTestItemPhase(finPolice.stages[1], 14) == 314 &&
                    DlsTestPhaseCount(finPolice.stages[1]) == 6 &&
                    DlsTestPhaseCount(finPolice.stages[2]) == 0;
                Check2(finPhasesOk);
                // The sheriff final is the same content under its
                // own model line: it binds to sheriff and parses
                // to the same stages, field for field.
                DlsCfg finSheriff;
                const bool finSheriffOk =
                    ParseDlsText(kDlsFinalXmlSheriff,
                                 sizeof(kDlsFinalXmlSheriff) - 1,
                                 "sheriff", finSheriff);
                bool finSame = finSheriffOk;
                for (int32_t s = 0; s < 3 && finSame; ++s) {
                    const DlsMode& a = finPolice.stages[s];
                    const DlsMode& b = finSheriff.stages[s];
                    if (a.itemCount != b.itemCount ||
                        a.siren != b.siren ||
                        a.steadySet != b.steadySet ||
                        a.steadyOn != b.steadyOn ||
                        a.steadyF18 != b.steadyF18 ||
                        a.brightness != b.brightness ||
                        a.boost != b.boost ||
                        a.pin != b.pin || a.pinClock != b.pinClock)
                        finSame = false;
                    for (int32_t i = 0; i < a.itemCount && finSame;
                         ++i)
                        if (a.items[i].kind != b.items[i].kind ||
                            a.items[i].id != b.items[i].id ||
                            a.items[i].seq != b.items[i].seq ||
                            a.items[i].phase != b.items[i].phase)
                            finSame = false;
                }
                Check2(finSame);
                const bool finParseOk = finPoliceOk && finPhasesOk &&
                                        finSame;
                const int32_t finPhaseTotal =
                    DlsTestPhaseCount(finPolice.stages[0]) +
                    DlsTestPhaseCount(finPolice.stages[1]);
                int32_t finSteadyTotal = 0;
                for (int32_t i = 0; i < kDlsMaxLights; ++i)
                    if (finPolice.stages[0].steadySet &
                        (1u << uint32_t(i)))
                        ++finSteadyTotal;
                // Compose against a stock table image: every word
                // a stage writes, asserted exactly — the authored
                // value where the stage carries one, the stock
                // word out of the image everywhere else.
                uint32_t snapImg[kDmSettingBlockSize / 4];
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    snapImg[w] = 0xA5000000u + uint32_t(w);
                snapImg[0x2C / 4] = 220;  // setting 13's stock BPM
                snapImg[(0x48u + 2u * 0x48u) / 4u + kDmColorOff / 4] =
                    0xFF804020u;  // light 3's stock colour (fixture 6)
                // Stage 0: all-ones on ids {1,2,5,6,9,10,11,14}
                // (light 6 is all-ones but NOT a steady member —
                // its +0x18 keeps the stock word: the recipe
                // lands on set members only), the phase on light
                // 14, the recipe float on the seven members, stock
                // words everywhere else, stock rate (no bpm /
                // boost in the finals).
                bool finCompose0 = true;
                for (int32_t l = 0; l < kSigLights; ++l) {
                    uint32_t f = 0, p = 0, h = 0, c = 0;
                    DlsComposeLightWords(finPolice.stages[0], l,
                                         snapImg, f, p, h, c);
                    const uint32_t base =
                        (0x48u + uint32_t(l) * 0x48u) / 4u;
                    const bool allOn =
                        l == 0 || l == 1 || l == 4 || l == 5 ||
                        l == 8 || l == 9 || l == 10 || l == 13;
                    if (f != (allOn ? 0xFFFFFFFFu : 0u))
                        finCompose0 = false;
                    const uint32_t wantP =
                        l == 13 ? DlsPhaseWordForHundredths(311)
                                : snapImg[base + kDmPhaseOff / 4];
                    if (p != wantP) finCompose0 = false;
                    const bool member =
                        (kFinSet0 & (1u << uint32_t(l))) != 0;
                    const uint32_t wantH =
                        member ? FloatBits(2.0f)
                               : snapImg[base + kDmF18Off / 4];
                    if (h != wantH) finCompose0 = false;
                    if (c != snapImg[base + kDmColorOff / 4])
                        finCompose0 = false;
                }
                Check2(finCompose0 &&
                       DlsStageRateWord(finPolice.stages[0],
                                        snapImg[0x2C / 4]) == 220 &&
                       FloatBits(2.0f) == 0x40000000u);
                // Stage 1: the wig-wag flashes bit-reversed, six
                // phases, the recipe float on members {1,9,10,11}.
                static const uint32_t kFinFlash1[20] = {
                    0xFFFFFFFFu, 0x55555555u, 0xAAAAAAAAu, 0xAAAAAAAAu,
                    0x55555555u, 0xFFFFFFFFu, 0x55555555u, 0xAAAAAAAAu,
                    0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0x55555555u,
                    0x55555555u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu,
                    0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
                bool finCompose1 = true;
                for (int32_t l = 0; l < kSigLights; ++l) {
                    uint32_t f = 0, p = 0, h = 0, c = 0;
                    DlsComposeLightWords(finPolice.stages[1], l,
                                         snapImg, f, p, h, c);
                    const uint32_t base =
                        (0x48u + uint32_t(l) * 0x48u) / 4u;
                    if (f != kFinFlash1[l]) finCompose1 = false;
                    const int32_t ph =
                        l == 1    ? 321
                        : l == 2  ? 322
                        : l == 6  ? 26
                        : l == 7  ? 598
                        : l == 10 ? 314
                        : l == 13 ? 314
                                  : -1;
                    const uint32_t wantP =
                        ph >= 0 ? DlsPhaseWordForHundredths(ph)
                                : snapImg[base + kDmPhaseOff / 4];
                    if (p != wantP) finCompose1 = false;
                    const bool member =
                        (kFinSet1 & (1u << uint32_t(l))) != 0;
                    const uint32_t wantH =
                        member ? FloatBits(2.0f)
                               : snapImg[base + kDmF18Off / 4];
                    if (h != wantH) finCompose1 = false;
                    if (c != snapImg[base + kDmColorOff / 4])
                        finCompose1 = false;
                }
                Check2(finCompose1 &&
                       DlsStageRateWord(finPolice.stages[1],
                                        snapImg[0x2C / 4]) == 220);
                // Zero residue across stage switches: a stage
                // composed over another stage's image equals the
                // same stage composed over the stock image, word
                // for word (the full restore on release is the
                // snapshot writeback, DlsMemWriteSnapshotBack).
                uint32_t imgA[kDmSettingBlockSize / 4];
                uint32_t imgB[kDmSettingBlockSize / 4];
                bool finResidue = true;
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    imgA[w] = imgB[w] = snapImg[w];
                DlsComposeStageImage(finPolice.stages[0], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[2], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[2], snapImg,
                                     imgB);
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    if (imgA[w] != imgB[w]) finResidue = false;
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    imgA[w] = imgB[w] = snapImg[w];
                DlsComposeStageImage(finPolice.stages[0], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[1], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[1], snapImg,
                                     imgB);
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    if (imgA[w] != imgB[w]) finResidue = false;
                Check2(finResidue);
                // Fixture 6: brightness + boost (the finals carry
                // neither; any v22 file renders whole). The
                // steady set implies its master with no steadyon=.
                static const char kDlsTestXml6[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\" bpm=\"1800\" "
                    "brightness=\"150\" boost=\"3520\" "
                    "steady=\"3\"><Sequences>"
                    "<Item id=\"3\" phase=\"1.57\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls6;
                const bool dlsParse6Ok =
                    ParseDlsText(kDlsTestXml6, sizeof(kDlsTestXml6) - 1,
                                 "police", parsedDls6);
                Check2(dlsParse6Ok && parsedDls6.stages[1].boost &&
                       parsedDls6.stages[1].brightness == 150 &&
                       parsedDls6.stages[1].bpm == 1800 &&
                       parsedDls6.stages[1].steadyOn &&
                       parsedDls6.stages[1].steadySet == (1u << 2) &&
                       DlsTestItemPhase(parsedDls6.stages[1], 3) == 157);
                // Compose: boost wins over bpm= for the rate word;
                // brightness scales the SNAPSHOT colour (light 3's
                // stock 0xFF804020 at x1.50 = 0xFFC06030 — the
                // editor's (v*h + 50) / 100 per channel, alpha
                // kept); the member's +0x18 takes the default
                // recipe float; the phase word is the authored one.
                uint32_t f6 = 0, p6 = 0, h6 = 0, c6 = 0;
                DlsComposeLightWords(parsedDls6.stages[1], 2, snapImg,
                                     f6, p6, h6, c6);
                Check2(DlsStageRateWord(parsedDls6.stages[1],
                                        snapImg[0x2C / 4]) == 3520 &&
                       c6 == 0xFFC06030u &&
                       DlsScaleColorWord(0xFF804020u, 150) ==
                           0xFFC06030u &&
                       DlsScaleColorWord(0xFF804020u, 100) ==
                           0xFF804020u &&
                       h6 == FloatBits(2.0f) &&
                       p6 == DlsPhaseWordForHundredths(157) &&
                       f6 == 0xFFFFFFFFu);
                // Rate precedence, isolated: bpm= alone wins over
                // stock; boost + bpm= writes the boost (fixture 6,
                // asserted in its compose above as well).
                Check2(DlsStageRateWord(parsedDls3.stages[1], 220) ==
                           3520 &&
                       DlsStageRateWord(parsedDls3.stages[2], 220) ==
                           220 &&
                       DlsStageRateWord(parsedDls6.stages[1], 220) ==
                           3520);
                // Fixture 7: malformed values read as absent,
                // never a crash and never a partial value: phases
                // past 6.28 and at finer precision, a non-numeric
                // steadyf, an out-of-range brightness, a boost
                // that is not "3520", out-of-range steady ids —
                // while the boundary phase 6.28 and the legacy
                // 3.1416 spelling land, an explicit steadyon="0"
                // holds the master off over a non-empty set, and
                // an attributes-only mode still counts present
                // (the editor's rule).
                static const char kDlsTestXml7[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\" steadyf=\"abc\" "
                    "brightness=\"500\" boost=\"3000\" "
                    "steady=\"0,21,3\" steadyon=\"0\"><Sequences>"
                    "<Item id=\"1\" phase=\"7.5\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"2\" phase=\"1.234\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"3\" phase=\"6.28\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"4\" phase=\"6.29\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"5\" phase=\"3.1416\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\" steadyon=\"1\" "
                    "brightness=\"120\" />"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls7;
                const bool dlsParse7Ok =
                    ParseDlsText(kDlsTestXml7, sizeof(kDlsTestXml7) - 1,
                                 "police", parsedDls7);
                Check2(dlsParse7Ok &&
                       DlsTestItemPhase(parsedDls7.stages[1], 1) ==
                           -1 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 2) ==
                           -1 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 3) ==
                           628 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 4) ==
                           -1 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 5) ==
                           314 &&
                       parsedDls7.stages[1].steadyF18 == 2.0f &&
                       parsedDls7.stages[1].brightness == -1 &&
                       !parsedDls7.stages[1].boost &&
                       parsedDls7.stages[1].steadySet == (1u << 2) &&
                       !parsedDls7.stages[1].steadyOn &&
                       parsedDls7.stages[2].present &&
                       parsedDls7.stages[2].itemCount == 0 &&
                       parsedDls7.stages[2].brightness == 120 &&
                       parsedDls7.stages[2].steadyOn);
                // v23 fixture 8: pin= / pintimes= parse — the
                // exact spellings land, absence reads Off /
                // Clock, malformed reads absent, and a mode
                // carrying ONLY pin attributes counts present
                // (the present rule covers pinNamed).
                static const char kDlsTestXml8[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 0\" pin=\"on\" "
                    "pintimes=\"fresh\"><Sequences>"
                    "<Item id=\"1\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\" pin=\"off\" "
                    "pintimes=\"clock\" />"
                    "<Mode name=\"Stage 2\" pin=\"banana\" "
                    "pintimes=\"later\"><Sequences>"
                    "<Item id=\"1\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls8;
                const bool dlsParse8Ok =
                    ParseDlsText(kDlsTestXml8, sizeof(kDlsTestXml8) - 1,
                                 "police", parsedDls8);
                Check2(dlsParse8Ok && parsedDls8.stages[0].pin &&
                       !parsedDls8.stages[0].pinClock &&
                       parsedDls8.stages[0].pinNamed);
                Check2(parsedDls8.stages[1].present &&
                       parsedDls8.stages[1].itemCount == 0 &&
                       !parsedDls8.stages[1].pin &&
                       parsedDls8.stages[1].pinClock &&
                       parsedDls8.stages[1].pinNamed);
                Check2(!parsedDls8.stages[2].pin &&
                       parsedDls8.stages[2].pinClock &&
                       !parsedDls8.stages[2].pinNamed);
                // Legacy files (no pin attributes anywhere —
                // the v22 fixtures and the finals) read pin
                // Off / Clock on every stage.
                Check2(!parsedDls6.stages[1].pin &&
                       parsedDls6.stages[1].pinClock &&
                       !finPolice.stages[0].pin &&
                       !finPolice.stages[1].pin &&
                       !finPolice.stages[2].pin &&
                       finPolice.stages[0].pinClock &&
                       finPolice.stages[1].pinClock &&
                       finPolice.stages[2].pinClock);
                // v23: the finals' head/tail items APPLY —
                // Stages 0/1 carry all four channels at
                // all-zero (Off), so all four header words
                // compose 0; Stage 2 carries none, so all four
                // compose the snapshot words (Auto).
                {
                    uint32_t ht[4];
                    DlsComposeHeadTailWords(finPolice.stages[0],
                                            snapImg, ht);
                    Check2(ht[0] == 0 && ht[1] == 0 && ht[2] == 0 &&
                           ht[3] == 0);
                    DlsComposeHeadTailWords(finPolice.stages[1],
                                            snapImg, ht);
                    Check2(ht[0] == 0 && ht[1] == 0 && ht[2] == 0 &&
                           ht[3] == 0);
                    DlsComposeHeadTailWords(finPolice.stages[2],
                                            snapImg, ht);
                    Check2(ht[0] == snapImg[0x30 / 4] &&
                           ht[1] == snapImg[0x34 / 4] &&
                           ht[2] == snapImg[0x38 / 4] &&
                           ht[3] == snapImg[0x3C / 4]);
                }
                // v23 fixture 9: head/tail compose semantics —
                // a Pattern item composes its authored word
                // bit-reversed (the editor's convention), Off
                // composes 0, On composes all-ones; an explicit
                // tail item WINS over tails="off" (and tails=
                // then does not reach the other tail channel
                // either: it applies only when NO tail items
                // are present); a tails=-only mode zeroes both
                // tail words and leaves the heads at snapshot.
                static const char kDlsTestXml9[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\" tails=\"off\">"
                    "<Sequences>"
                    "<Item id=\"leftHeadLight\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "<Item id=\"rightHeadLight\" "
                    "sequence=\"00000000000000000000000000000000\" />"
                    "<Item id=\"leftTailLight\" "
                    "sequence=\"01010101010101010101010101010101\" />"
                    "<Item id=\"rightTailLight\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\" tails=\"off\">"
                    "<Sequences>"
                    "<Item id=\"1\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls9;
                const bool dlsParse9Ok =
                    ParseDlsText(kDlsTestXml9, sizeof(kDlsTestXml9) - 1,
                                 "police", parsedDls9);
                {
                    uint32_t ht[4];
                    uint32_t lhSeq = 0, ltSeq = 0;
                    for (int32_t i = 0;
                         i < parsedDls9.stages[1].itemCount; ++i) {
                        const DlsSeqItem& it =
                            parsedDls9.stages[1].items[i];
                        if (it.kind == kDlsHeadL) lhSeq = it.seq;
                        if (it.kind == kDlsTailL) ltSeq = it.seq;
                    }
                    DlsComposeHeadTailWords(parsedDls9.stages[1],
                                            snapImg, ht);
                    Check2(dlsParse9Ok &&
                           ht[0] == DlsBitReverse32(lhSeq) &&
                           ht[0] != 0 && ht[0] != 0xFFFFFFFFu &&
                           ht[0] != snapImg[0x30 / 4] &&
                           ht[1] == 0 &&
                           ht[2] == DlsBitReverse32(ltSeq) &&
                           ht[2] != 0 && ht[3] == 0xFFFFFFFFu);
                    DlsComposeHeadTailWords(parsedDls9.stages[2],
                                            snapImg, ht);
                    Check2(ht[0] == snapImg[0x30 / 4] &&
                           ht[1] == snapImg[0x34 / 4] &&
                           ht[2] == 0 && ht[3] == 0);
                }
                // v23: stage-switch residue INCLUDING the
                // header words — the finals' Stage 0 (all-zero
                // head/tail) composed over Stage 2's image and
                // vice versa equals each composed over stock.
                {
                    uint32_t imgC[kDmSettingBlockSize / 4];
                    uint32_t imgD[kDmSettingBlockSize / 4];
                    bool htResidue = true;
                    for (uint64_t w = 0;
                         w < kDmSettingBlockSize / 4; ++w)
                        imgC[w] = imgD[w] = snapImg[w];
                    DlsComposeStageImage(finPolice.stages[2],
                                         snapImg, imgC);
                    DlsComposeStageImage(finPolice.stages[0],
                                         snapImg, imgC);
                    DlsComposeStageImage(finPolice.stages[0],
                                         snapImg, imgD);
                    for (uint64_t w = 0;
                         w < kDmSettingBlockSize / 4; ++w)
                        if (imgC[w] != imgD[w]) htResidue = false;
                    Check2(htResidue && imgD[0x30 / 4] == 0 &&
                           imgD[0x38 / 4] == 0);
                }
                // v23, CORRECTED 2026-10-25: the siren
                // runtime's transition table (DlsSirenStep,
                // pure). The plan has NO siren write at all —
                // engagement is never the stage's business.
                // Auto rows write nothing (no mute, no
                // ACT_AS_IF); Off entry and Off steady are the
                // same row — mute write true + ACT_AS_IF write
                // false, re-asserted only; the exit restores
                // muted to the manual toggle's CURRENT latent
                // and ACT_AS_IF to the live engagement.
                {
                    DlsSirenPlan sp;
                    sp = DlsSirenStep(false, false, false, false,
                                      true);
                    Check2(!sp.setMuted && !sp.setActAsIf &&
                           !sp.latch);
                    sp = DlsSirenStep(false, false, false, true,
                                      true);
                    Check2(!sp.setMuted && !sp.setActAsIf &&
                           !sp.latch);
                    sp = DlsSirenStep(true, false, false, false,
                                      true);
                    Check2(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.latch);
                    sp = DlsSirenStep(true, false, false, true,
                                      false);
                    Check2(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.latch);
                    sp = DlsSirenStep(true, true, true, true,
                                      true);
                    Check2(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.latch);
                    sp = DlsSirenStep(true, true, true, false,
                                      false);
                    Check2(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.latch);
                    sp = DlsSirenStep(false, true, true, true,
                                      true);
                    Check2(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && sp.actAsIfValue &&
                           !sp.latch);
                    sp = DlsSirenStep(false, true, true, false,
                                      true);
                    Check2(sp.setMuted && !sp.mutedValue &&
                           sp.setActAsIf && sp.actAsIfValue &&
                           !sp.latch);
                    sp = DlsSirenStep(false, true, true, true,
                                      false);
                    Check2(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           !sp.latch);
                    sp = DlsSirenStep(false, true, true, false,
                                      false);
                    Check2(sp.setMuted && !sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           !sp.latch);
                    // The effective state the mod's own
                    // consumers read: native state masked by
                    // the latch, nothing else.
                    Check2(DlsSirenApplyLatch(true, false) &&
                           !DlsSirenApplyLatch(true, true) &&
                           !DlsSirenApplyLatch(false, false) &&
                           !DlsSirenApplyLatch(false, true));
                }
                // v23, corrected: the siren state line's
                // shape, pinned exactly — the Off line is the
                // acceptance shape (system engaged, audio
                // muted, act-as-if off, effective state off).
                {
                    StrBuf sl;
                    DlsSirenStateLine(sl, 0, true, false, true,
                                      false, false, false, true);
                    const char* wantOff =
                        "siren state: stage=0 sirenOn=1 audioOn=0 "
                        "muted=1 actAsIf=0 hasSirenOn=0 toggle=0 "
                        "owner=stage-off";
                    bool shapeOk = sl.len ==
                        int32_t(sizeof("siren state: stage=0 "
                                       "sirenOn=1 audioOn=0 muted=1 "
                                       "actAsIf=0 hasSirenOn=0 "
                                       "toggle=0 owner=stage-off") -
                                1);
                    for (int32_t i = 0; shapeOk && wantOff[i]; ++i)
                        if (sl.buf[i] != wantOff[i]) shapeOk = false;
                    Check2(shapeOk);
                    StrBuf sl2;
                    DlsSirenStateLine(sl2, 3, true, false, true,
                                      true, true, true, false);
                    const char* wantAuto =
                        "siren state: stage=3 sirenOn=1 audioOn=0 "
                        "muted=1 actAsIf=1 hasSirenOn=1 toggle=1 "
                        "owner=toggle";
                    bool shapeOk2 = sl2.len ==
                        int32_t(sizeof("siren state: stage=3 "
                                       "sirenOn=1 audioOn=0 muted=1 "
                                       "actAsIf=1 hasSirenOn=1 "
                                       "toggle=1 owner=toggle") -
                                1);
                    for (int32_t i = 0; shapeOk2 && wantAuto[i];
                         ++i)
                        if (sl2.buf[i] != wantAuto[i])
                            shapeOk2 = false;
                    Check2(shapeOk2);
                }
                // Lag fix, 2026-10-25: the station-log save
                // throttle predicate (pure). Dirty + a full
                // interval elapsed = due; not dirty or early =
                // wait (the dirty flag outlives the wait, so
                // nothing is lost); the timer wrap reads due,
                // never stuck.
                Check2(StationLogSaveDue(true, 5000u, 4000u) &&
                       !StationLogSaveDue(true, 4999u, 4000u) &&
                       !StationLogSaveDue(false, 9000u, 0u));
                Check2(StationLogSaveDue(true, 1000u,
                                         4294966796u) &&
                       !StationLogSaveDue(true, 400u,
                                          4294966796u));
                // Lag fix, 2026-10-25: the rt line's
                // transition signature (pure). The steady Off
                // tuple (his hardware line: stage 1, engaged,
                // muted, act-as-if off, effective off) repeats
                // identically — no second push; flipping any
                // single reported output changes the signature
                // — a push.
                {
                    const uint32_t offSteady =
                        DlsSirenRtSignature(1, true, true, true,
                                            false, true, false,
                                            false, false);
                    Check2(offSteady ==
                           DlsSirenRtSignature(1, true, true,
                                               true, false, true,
                                               false, false,
                                               false));
                    Check2(
                        offSteady !=
                            DlsSirenRtSignature(2, true, true,
                                                true, false, true,
                                                false, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, false, true,
                                                true, false, true,
                                                false, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, false,
                                                true, false, true,
                                                false, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, true,
                                                false, false, true,
                                                false, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, true,
                                                true, true, true,
                                                false, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, true,
                                                true, false, false,
                                                false, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, true,
                                                true, false, true,
                                                true, false,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, true,
                                                true, false, true,
                                                false, true,
                                                false) &&
                        offSteady !=
                            DlsSirenRtSignature(1, true, true,
                                                true, false, true,
                                                false, false,
                                                true));
                }
                // Lag fix, 2026-10-25: the pin locate cache
                // (pure key + header tests). A hit needs the
                // block and every key part equal; the plausible
                // header is the locate proof's two cheap words
                // (self-address low32 + size 0x190).
                {
                    DlsCfg otherCfg{};
                    Check2(
                        DlsPinCacheHit(0x1000, 0x2000, &finPolice,
                                       1, 13, 0x2000, &finPolice,
                                       1, 13) &&
                        !DlsPinCacheHit(0, 0x2000, &finPolice, 1,
                                        13, 0x2000, &finPolice, 1,
                                        13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &finPolice,
                                        1, 13, 0x3000, &finPolice,
                                        1, 13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &finPolice,
                                        1, 13, 0x2000, &otherCfg,
                                        1, 13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &finPolice,
                                        1, 13, 0x2000, &finPolice,
                                        2, 13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &finPolice,
                                        1, 13, 0x2000, &finPolice,
                                        1, 14));
                    Check2(
                        DlsPinHeaderPlausible(0x710001000ull,
                                              0x00001000u,
                                              0x190) &&
                        !DlsPinHeaderPlausible(0x710001000ull,
                                               0x00001004u,
                                               0x190) &&
                        !DlsPinHeaderPlausible(0x710001000ull,
                                               0x00001000u,
                                               0x180) &&
                        !DlsPinHeaderPlausible(0, 0, 0x190));
                }
                // Stage 3 is the default stage on a car (his
                // rule, 2026-10-24 — the launch state): a fresh
                // instance and a fresh memory backend sit at
                // Stage 3 before any input, and DlsAttach lands
                // the instance there too.
                DlsInstance dlsProbe;
                DlsMemState dlsMemProbe;
                Check2(dlsProbe.stage == kDlsStageDefault &&
                       dlsMemProbe.apStage == kDlsStageDefault);
                DlsAttach(dlsProbe, 0, &parsedDls4, 1, 0, 1);
                Check2(dlsProbe.stage == kDlsStageDefault);
                // The Stanier consumer (STAGE1-STANIER-SPEC §6):
                // embedded Stage 0 (the default config's number
                // for the spec's look, since the 2026-10-24
                // rename) = all-ones sequences x20 + siren/bpm/
                // tails as authored (siren="off" is a runtime
                // behaviour since 2026-10-25, DlsSirenTick).
                bool stanierAllOn = embPolice.stages[0].itemCount == 20;
                for (int32_t i = 0; i < embPolice.stages[0].itemCount;
                     ++i)
                    if (embPolice.stages[0].items[i].seq != kDlsSeqAllOn)
                        stanierAllOn = false;
                Check2(stanierAllOn);
                Check2(embPolice.stages[0].siren == 1 &&
                       embPolice.stages[0].bpm == 3520 &&
                       embPolice.stages[0].tails == 1);
                Check2(embPolice.cycleLen == 4 &&
                       embPolice.cycleStage[0] == 0 &&
                       embPolice.cycleStage[1] == 1 &&
                       embPolice.cycleStage[2] == 2 &&
                       embPolice.cycleStage[3] == 3);
                // The default config's Stage 2 is authored
                // stock: the canonical stock mode, field for
                // field equal to its Stage 3 slot.
                Check2(embPolice.stages[2].present &&
                       embPolice.stages[2].applyDefaultSiren &&
                       embPolice.stages[2].itemCount == 0 &&
                       embPolice.stages[2].bpm ==
                           embPolice.stages[3].bpm &&
                       embPolice.stages[2].tails ==
                           embPolice.stages[3].tails &&
                       embPolice.stages[2].siren ==
                           embPolice.stages[3].siren);
                // The embedded walk is the full fixed cycle:
                // from the default stage 3 the taps run
                // 3 -> 0 -> 1 -> 2 -> 3.
                Check2(DlsStageStep(&embPolice, 3, 1) == 0 &&
                       DlsStageStep(&embPolice, 0, 1) == 1 &&
                       DlsStageStep(&embPolice, 1, 1) == 2 &&
                       DlsStageStep(&embPolice, 2, 1) == 3 &&
                       DlsStageStep(&embPolice, 0, -1) == 3);
                int32_t dlsSrc = 0, dlsSel = 0;
                const DlsCfg* sheriffCfg =
                    DlsResolve(0x9BAA707Cu, dlsSrc, dlsSel);
                Check2(sheriffCfg != nullptr &&
                       (dlsSrc == 1 || dlsSrc == 2 || dlsSrc == 3));
                int32_t garageStations = 0;
                for (int i = 0; i < 11; ++i) {
                    const StationDef& s = kStations[i];
                    const bool hasG = s.garageX != 0.0f || s.garageY != 0.0f ||
                                      s.garageZ != 0.0f;
                    const bool hasS = s.spawnX != 0.0f || s.spawnY != 0.0f ||
                                      s.spawnZ != 0.0f;
                    if (hasG || hasS) ++garageStations;
                }
                Check2(garageStations == 9);
                // Phase 4 duty-flow tables (dutyflow_tables.h, all
                // generated from the LSPDFR 0.4.9 XML): the agency
                // vehicle lists total 21 entries, each a nonzero
                // model with a display name; NYSP's pair — the two
                // snow vehicles — sits at the END of its list, in
                // source order.
                int32_t dutyVehTotal = 0;
                bool dutyVehOk = true;
                for (int32_t a = 0; a < 16; ++a) {
                    const AgencyVehiclesDef& av = kAgencyVehicles[a];
                    dutyVehTotal += av.count;
                    if (av.count < 0 || av.count > 8) dutyVehOk = false;
                    for (int32_t i = 0; i < av.count; ++i)
                        if (!av.items[i].model || !av.items[i].name)
                            dutyVehOk = false;
                }
                Check2(dutyVehTotal == 21 && dutyVehOk);
                const bool snowOk =
                    kAgencyVehicles[3].count == 2 &&
                    kAgencyVehicles[3].items[0].model == 0xA46462F7u &&
                    kAgencyVehicles[3].items[1].model == 0x95F4C618u;
                Check2(snowOk);
                // Duty points: 11 (one per station); Downtown's is
                // LSPDFR's hardcoded locker-room position, exact.
                const bool pointsOk =
                    int32_t(sizeof(kDutyPoints) /
                            sizeof(kDutyPoints[0])) == 11 &&
                    kDutyPoints[4].x == 452.57f &&
                    kDutyPoints[4].y == -992.75f &&
                    kDutyPoints[4].z == 30.69f;
                Check2(pointsOk);
                // Corrected selector pins (2026-10-19): MRPD's
                // garage spawn sits inside the garage at LSPDFR's
                // values. (The warp-out target pins that rode
                // here are gone with the flow itself — the
                // kStationWarps table was retired when Select &
                // Continue stopped warping out to the lot; the
                // stations.xml cam-offset pins went earlier, with
                // the deleted sweep rig.)
                const bool spawnOk =
                    kStations[4].spawnX == 435.76f &&
                    kStations[4].spawnY == -1017.74f &&
                    kStations[4].spawnZ == 28.48f &&
                    kStations[4].spawnHeading == 90.0f;
                Check2(spawnOk);
                // Selector roster (2026-10-19): the full list
                // every cop gets — 18 cars, the union of the
                // agency tables, `police` (0x79FBB0C5) first,
                // every entry a real model with a name, no model
                // twice. This replaces the retired warp check in
                // the PHASE4 conjunction (same strength: a wrong
                // roster fails the line). police4 (0x8A63C7B9,
                // "Unmarked Cruiser") rides at index 3 by the
                // generator's 2026-10-20 amendment — described
                // in the data but in no agency's loadout list.
                bool rosterOk = kSceneRoster.count == 18 &&
                                kSceneRoster.items != nullptr &&
                                kSceneRoster.items[0].model ==
                                    0x79FBB0C5u &&
                                kSceneRoster.items[3].model ==
                                    0x8A63C7B9u;
                for (int32_t i = 0; i < kSceneRoster.count; ++i) {
                    if (!kSceneRoster.items[i].model ||
                        !kSceneRoster.items[i].name)
                        rosterOk = false;
                    for (int32_t j = i + 1; j < kSceneRoster.count;
                         ++j)
                        if (kSceneRoster.items[j].model ==
                            kSceneRoster.items[i].model)
                            rosterOk = false;
                }
                Check2(rosterOk);
                // Police Locker tables (2026-10-19): the 36
                // named character presets (cop_presets.xml) —
                // every one named, modelled, on a real agency,
                // LSPD holding its six. The presets' census
                // stays as a DATA assert: the Character row is
                // gone from the locker (2026-10-19), so the
                // table ships as data only, like the parked
                // outfit catalog below. The locker frame: the
                // off-duty rows are Outfit / Last Duty Outfit /
                // the six uniform sliders / Inventory /
                // Confirm, a description on every row, and the
                // LXP13 last-duty store loaded with its record
                // inside the uniform range. The uniform
                // selection is the ORIGINAL LSPDNX's
                // (original), restored 2026-10-19 and
                // checked below against its converted tables;
                // the LSPDFR outfit catalog stays parked and
                // the dormant LXP5 store still loads, its
                // picks validated against the parked count.
                bool presetOk = kCharPresetCount == 36;
                int32_t presetCount = 0, lspdPresets = 0;
                for (int32_t i = 0; i < kCharPresetCount; ++i) {
                    const CharPresetDef& cp = kCharPresets[i];
                    if (!cp.name || !cp.model || cp.agency < 0 ||
                        cp.agency > 15)
                        presetOk = false;
                    else
                        ++presetCount;
                    if (cp.agency == 0) ++lspdPresets;
                }
                presetOk = presetOk && presetCount == 36 &&
                           lspdPresets == 6;
                Check2(presetOk);
                const bool lockerOk =
                    LockerMenuRowCount() == 10 &&
                    LockerMenuRowDesc(0) && LockerMenuRowDesc(1) &&
                    LockerMenuRowDesc(2) && LockerMenuRowDesc(3) &&
                    LockerMenuRowDesc(4) && LockerMenuRowDesc(5) &&
                    LockerMenuRowDesc(6) && LockerMenuRowDesc(7) &&
                    LockerMenuRowDesc(8) && LockerMenuRowDesc(9) &&
                    g_lastDutyStore != nullptr &&
                    (!g_lastDutyStore->present ||
                     (g_lastDutyStore->uniform >= -1 &&
                      g_lastDutyStore->uniform < kUniformCount));
                Check2(lockerOk);
                // The restored uniform selection (the original
                // LSPDNX's, converted by tools/gen_uniform_
                // tables.py from the original sources): the
                // 9-model picker with its names, descriptions
                // and model hashes pinned; the creator map
                // resolving every agency x gender into the
                // picker and reaching all 9; the female-model
                // flags; the 7 slots with their dev_ng ids and
                // None ranges; the globals' defaults.
                bool uniformOk = kUniformCount == 9 &&
                                 kCharSlotCount == 7;
                {
                    static const uint32_t kWantModels[9] = {
                        0x5E3DA4A4u, 0x15F8700Du, 0x739B1EF5u,
                        0xB144F9B9u, 0x4161D042u, 0x7B8B434Bu,
                        0x8D8F1B10u, 0xEF7135AEu, 0x9FC7F637u};
                    static const int32_t kWantFemale[6] = {1, 1, 0,
                                                           1, 0, 0};
                    static const int32_t kWantKind[7] = {0, 0, 0, 0,
                                                         0, 0, 1};
                    static const int32_t kWantId[7] = {11, 0, 3, 8,
                                                       9, 10, 0};
                    static const int32_t kWantNone[7] = {0, 0, 0, 1,
                                                         1, 1, 1};
                    static const int32_t kWantDef[7] = {0, 0, 0, 0,
                                                        0, 0, -1};
                    bool reach[9] = {};
                    for (int32_t i = 0; i < 9; ++i) {
                        if (!kUniforms[i].name || !kUniforms[i].desc)
                            uniformOk = false;
                        if (kUniforms[i].model != kWantModels[i])
                            uniformOk = false;
                    }
                    for (int32_t a = 0; a < 6; ++a) {
                        if (kCharFemaleOk[a] != kWantFemale[a])
                            uniformOk = false;
                        for (int32_t g = 0; g < 2; ++g) {
                            const int32_t u = kCharMap[a][g];
                            if (u < 0 || u > 8) uniformOk = false;
                            else reach[u] = true;
                        }
                    }
                    for (int32_t i = 0; i < 9; ++i)
                        if (!reach[i]) uniformOk = false;
                    for (int32_t s = 0; s < 7; ++s) {
                        if (!kCharSlots[s].label) uniformOk = false;
                        if (kCharSlots[s].kind != kWantKind[s] ||
                            kCharSlots[s].id != kWantId[s] ||
                            kCharSlots[s].allowNone != kWantNone[s])
                            uniformOk = false;
                        if (kCharDefaults[s] != kWantDef[s])
                            uniformOk = false;
                    }
                }
                Check2(uniformOk);
                bool parkedOk = g_outfitStore != nullptr &&
                                kParkedOutfitEntryCount == 144;
                if (parkedOk)
                    for (int32_t a = 0; a < 16; ++a) {
                        const int32_t e = g_outfitStore->picks[a].entry;
                        if (e < -1 || e >= kParkedOutfitEntryCount)
                            parkedOk = false;
                    }
                Check2(parkedOk);
                // Traffic Manager tables (tm_tables.h, generated
                // from the prep CSV): the shipped catalog is the
                // CSV's census props minus the casino barricade
                // (his word), plus the Spike Strip and the MP
                // Traffic Cone appended at his word = 48, in the
                // CSV's family order — counts 4/9/9/15/5/6 —
                // every row named with a nonzero model and a
                // radius from the catalog's own set.
                // Validation runs here (it is idempotent and the
                // TM tick runs it lazily otherwise) so the report
                // carries the live streamable count; the binary
                // scene format round-trips synthetic records
                // through serialize -> CRC -> parse intact.
                TmValidateCatalog();
                int32_t famCount[6] = {0, 0, 0, 0, 0, 0};
                bool tmCatOk = kTmCatalogCount == 48;
                for (int32_t i = 0; i < kTmCatalogCount; ++i) {
                    const TmPropDef& d = kTmCatalog[i];
                    if (!d.name || !d.model) tmCatOk = false;
                    if (d.family < 0 || d.family > 5) tmCatOk = false;
                    else famCount[d.family]++;
                    if (d.radius100 != 0 && d.radius100 != 45 &&
                        d.radius100 != 60 && d.radius100 != 80 &&
                        d.radius100 != 150 && d.radius100 != 200 &&
                        d.radius100 != 250)
                        tmCatOk = false;
                }
                tmCatOk = tmCatOk && famCount[0] == 4 &&
                          famCount[1] == 9 && famCount[2] == 9 &&
                          famCount[3] == 15 && famCount[4] == 5 &&
                          famCount[5] == 6;
                Check2(tmCatOk);
                const bool tmSceneOk = TmSceneSelfTest();
                Check2(tmSceneOk);
                Check2(kTmMaxPlaced == 250 && kTmSceneSlots == 4);
                // DUI Checkpoint (PHASE5 family): the generated
                // template tables' totals, the re-anchor round
                // trip, the incidence clock and the cleanup
                // dry-run — every printed field assigned below.
                ChkTestOut chkOut;
                (void)ChkSelfTest(chkOut);
                Check2(chkOut.tplOk);
                Check2(chkOut.anchorOk);
                Check2(chkOut.incidOk);
                Check2(chkOut.cleanOk);
                Check2(chkOut.homeOk);
                // The preview starts cold at boot: no entity, no load
                // in flight, no wanted target — it arms only from the
                // vehicle selection scene now (its behavior is
                // hardware-verified).
                Check2(g_garage.preview == 0 && g_garage.previewStage == 0 &&
                       g_garage.previewWantModel == 0 &&
                       !g_garage.previewBlocked);
                // PHASE6 (Records & Court): the generated CompuLite
                // tables are the pack's own counts, and every entry
                // keeps the invariants the court math leans on —
                // groups tile the table contiguously, fines are
                // positive, jail ranges are ordered (or life),
                // traffic charges carry their license fields.
                bool clTablesOk = kClChargeCount == 255 &&
                                  kClChargeGroupCount == 22 &&
                                  kClCitationCount == 118 &&
                                  kClCitationGroupCount == 9 &&
                                  kClPatItemCount == 63 &&
                                  kClVehItemCount == 98;
                if (kClChargeGroupFirst[0] != 0 ||
                    kClChargeGroupFirst[kClChargeGroupCount] !=
                        kClChargeCount)
                    clTablesOk = false;
                for (int32_t i = 0; i < kClChargeCount && clTablesOk;
                     ++i) {
                    const ClChargeDef& c = kClCharges[i];
                    if (!c.name || c.fine <= 0) clTablesOk = false;
                    if (c.group < 0 || c.group >= kClChargeGroupCount)
                        clTablesOk = false;
                    else if (i < kClChargeGroupFirst[c.group] ||
                             i >= kClChargeGroupFirst[c.group + 1])
                        clTablesOk = false;
                    if (c.jailMax != -1 && c.jailMax < c.jailMin)
                        clTablesOk = false;
                    if (c.probation < 0 || c.probation > 100)
                        clTablesOk = false;
                    // revokeChance carries NO <=100 bound:
                    // it is a CompRndPct threshold (>=100 is
                    // certainty by construction), and the
                    // pack itself ships 500 for "(F)Hit and
                    // Run (Victim Injured)" — the old bound
                    // failed this check on hardware
                    // (2026-10-19) against faithfully ported
                    // data. suspChance keeps its bound: all
                    // 255 entries satisfy it.
                    if (c.suspChance >= 0 &&
                        (c.suspChance > 100 ||
                         c.suspMax < c.suspMin))
                        clTablesOk = false;
                }
                for (int32_t i = 0; i < kClCitationCount && clTablesOk;
                     ++i) {
                    const ClCitationDef& c = kClCitations[i];
                    if (!c.name || c.fine < 0) clTablesOk = false;
                    if (c.group < 0 || c.group >= kClCitationGroupCount)
                        clTablesOk = false;
                    else if (i < kClCitationGroupFirst[c.group] ||
                             i >= kClCitationGroupFirst[c.group + 1])
                        clTablesOk = false;
                }
                int32_t clPatDraw = 0, clVehDraw = 0;
                for (int32_t i = 0; i < kClPatItemCount; ++i) {
                    if (!kClPatItems[i].name) clTablesOk = false;
                    if (kClPatItems[i].sev < 2) clPatDraw++;
                }
                for (int32_t i = 0; i < kClVehItemCount; ++i) {
                    if (!kClVehItems[i].name) clTablesOk = false;
                    if (kClVehItems[i].sev < 2) clVehDraw++;
                }
                clTablesOk = clTablesOk && clPatDraw == kClPatDrawCount &&
                             clVehDraw == kClVehDrawCount;
                Check2(clTablesOk);
                // The records stores roundtrip through their own
                // serialize/parse pair (synthetic records, pure
                // buffer work — the live stores are untouched).
                const bool clRecordsOk = RecordsSelfTest();
                Check2(clRecordsOk);
                // The section 19 mapping: every offence files
                // under a real citation carrying a fine (the
                // offence table itself lives below the self-test;
                // the generator asserted the mapped names).
                bool clMapOk = true;
                for (int32_t i = 0; i < 15; ++i) {
                    const int32_t idx = kClOffenceCitation[i];
                    if (idx < 0 || idx >= kClCitationCount ||
                        kClCitations[idx].fine <= 0)
                        clMapOk = false;
                }
                Check2(clMapOk);
                // PHASE7 (Radar + ALPR): the tools settings
                // roundtrip through their pack/unpack pair, the
                // ALPR flag derivation is deterministic and reads
                // standing record truth, and the radar zone
                // classifier puts synthetic cars in the right
                // quadrants (all pure checks — RADAR-ALPR.md).
                const bool toolsStoreOk = ToolsStoreSelfTest();
                Check2(toolsStoreOk);
                const bool toolsAlprOk = ToolsAlprSelfTest();
                Check2(toolsAlprOk);
                const bool toolsRadarOk = ToolsRadarSelfTest();
                Check2(toolsRadarOk);
                // PHASE8 (Custody): the dropoff table is exactly
                // the five stations.xml points (MRPD exact, county
                // flags on the sheriff pair) with nearest-point
                // math landing on its own points; the booking
                // write's arrests byte roundtrips through the
                // records pack pair at its edge values; the
                // transport model choice follows the delivery
                // dropoff's county flag.
                const bool custodyDropOk = CustodyDropsSelfTest();
                Check2(custodyDropOk);
                const bool custodyArrOk = CustodySelfTest();
                Check2(custodyArrOk);
                const bool custodyModelOk = CustodyModelSelfTest();
                Check2(custodyModelOk);
                const bool custodyPresOk = CustodyPresentSelfTest();
                Check2(custodyPresOk);
                const bool custodyTxOk = CustodyTransportSelfTest();
                Check2(custodyTxOk);
                // Transport options 1+2: the prison-bus
                // table's exactness (Paleto + LSIA only), the
                // seat-order mapping, the batch constants
                // (registry NOT raised), and the escort
                // accessor's van/bus resolution.
                const bool custodyBusOk = CustodyBusSelfTest();
                Check2(custodyBusOk);
                // Callouts (PHASE9): the descriptor table's
                // integrity + per-archetype counts (with the
                // generated zone table's count asserted against
                // regions.xml's unique entries), the settings
                // store's pack/unpack roundtrip, and a
                // native-free dry run of the offer/accept/
                // resolve/cleanup state machine plus the
                // registry invariant.
                const bool coTableOk = CalloutsTableSelfTest();
                Check2(coTableOk);
                const bool coStoreOk = CalloutsStoreSelfTest();
                Check2(coStoreOk);
                const bool coMachineOk = CalloutsMachineSelfTest();
                Check2(coMachineOk);
                // Callout Manager (PHASE9, prep 0b): the
                // locked roster's integrity + the unified
                // list's filter walks (All / tiers /
                // archetypes) + the window math.
                const bool coMgrOk = CalloutMgrSelfTest();
                Check2(coMgrOk);
                // Tier 4 choreography (prep section 7): the
                // beat-sheet format's integrity (descriptor
                // binding, section 4.4 sizing, mandatory
                // timeouts, twin coverage for every sync beat)
                // and the Scene Director's dry run (sheet
                // start, beat advance, timeout degrade).
                const bool coChoreoOk = CalloutChoreoSelfTest();
                Check2(coChoreoOk);
                const bool coChoreoMachineOk =
                    CalloutChoreoMachineSelfTest();
                Check2(coChoreoMachineOk);
                // Backup (PHASE10): the generated matrix's
                // integrity + capability doctrine, a native-free
                // dry run of the registry's slot/cap/dismiss
                // rules plus the settings roundtrip, and region
                // resolution + pick sanity against the tables.
                const bool bkMatrixOk = BackupMatrixSelfTest();
                Check2(bkMatrixOk);
                const bool bkRegistryOk = BackupRegistrySelfTest();
                Check2(bkRegistryOk);
                const bool bkPickOk = BackupPickSelfTest();
                Check2(bkPickOk);
                // Auto-panic (Deadly Weapons section 1): the
                // ported weapons table's integrity, and a dry
                // run of the trigger / cooldown / escalation
                // decision machine + the settings roundtrip.
                const bool bkPanicOk = BackupPanicSelfTest();
                Check2(bkPanicOk);
                const bool bkAutoPanicOk = BackupAutoPanicSelfTest();
                Check2(bkAutoPanicOk);
                // Better EMS: the hospital table's nearest
                // picks, the patient registry dry run, and
                // the composition rule dry run.
                const bool bkEmsHospOk = EmsTablesSelfTest();
                Check2(bkEmsHospOk);
                const bool bkEmsPatientsOk = EmsPatientsSelfTest();
                Check2(bkEmsPatientsOk);
                const bool bkEmsComposeOk = EmsComposeSelfTest();
                Check2(bkEmsComposeOk);
                // G-04: the abort cleanup's ownership gate,
                // dry-run over a local registry — the serial
                // token selects exactly the incident's own
                // ambulance + fire unit and nothing else (a
                // re-dispatched or non-EMS unit is never
                // claimed). The dismissal itself tasks live
                // crews; it is hardware-verified, not dry-run.
                const bool bkEmsAbortOk = EmsAbortSelfTest();
                Check2(bkEmsAbortOk);
                // Pursuit (PHASE11): the latch table's shape
                // (two latch points, one struct), the phase
                // profile table's escalation invariants, and
                // the Tier 2 descriptor counts on the callout
                // builders.
                const bool puLatchOk = PursuitLatchSelfTest();
                Check2(puLatchOk);
                const bool puPhaseOk = PursuitPhaseSelfTest();
                Check2(puPhaseOk);
                const bool puT2Ok = PursuitT2SelfTest();
                Check2(puT2Ok);
                // Pursuit levels + the roadblock deployment
                // engine (section 2b): the 90 s level ladder,
                // the cumulative composition table, the
                // roadblock capability pool and a clean
                // deployment record.
                const bool puLevelOk = PursuitLevelSelfTest();
                Check2(puLevelOk);
                const bool puDeployOk = PursuitDeploySelfTest();
                Check2(puDeployOk);
                // Welcome screen (PHASE0 family): the prebuilt
                // panel's shape — the builder's element census,
                // the 7 controls rows, the verbatim bottom and
                // duty lines, the 30 s lifetime constant and the
                // once-per-session state at rest (pending, gate
                // down). Building here is the panel's one build:
                // the show later only stamps the clock.
                int32_t welcomeElems = 0, welcomeCensus = 0;
                const bool welcomeOk =
                    WelcomeSelfTest(welcomeElems, welcomeCensus);
                Check2(welcomeOk);
                // Pin hardening (K-02/K-03, 2026-10-20): four
                // counted lines for the coverage gaps — the
                // DoorLock catalog invariant, the headlight
                // handler's probe triplet, the section 20
                // service watchdog constants, and every
                // journaled store's LXP tag.
                const bool doorLockOk = DoorLockCatalogSelfTest();
                Check2(doorLockOk);
                // DoorLock fixes (2026-10-30): three counted lines
                // for the fix seams — the D-1 engine-cell
                // quantization, the §1.4 fan acceptance test, and
                // the D-5 split predicate. Pure logic only: no
                // native is exercised by any of them.
                const bool doorCellOk = DoorLockCellSelfTest();
                Check2(doorCellOk);
                const bool doorFanOk = DoorFanAcceptSelfTest();
                Check2(doorFanOk);
                const bool doorSplitOk = DoorSplitDetectSelfTest();
                Check2(doorSplitOk);
                const bool headlightOk = HeadlightProbesSelfTest();
                Check2(headlightOk);
                const bool svcPinsOk = SvcPinsSelfTest();
                Check2(svcPinsOk);
                const bool storeTagsOk = StoreTagsSelfTest();
                Check2(storeTagsOk);
                // FaceStore (LXP15, EUP Stage 2): the tag pin
                // plus a synthetic record pack/parse roundtrip
                // at the frozen offsets (token w0, blend w2,
                // mixes w8, overlays w13..w25).
                FaceStore faceA, faceB;
                faceA.token = 0xFACE1234u;
                faceA.present = true;
                for (int i = 0; i < 6; ++i) faceA.blend[i] = 20 + i;
                faceA.blendMix[0] = 0.1f;
                faceA.blendMix[1] = 0.2f;
                faceA.blendMix[2] = 0.3f;
                faceA.isParent = true;
                faceA.eyeColour = 2;
                for (int i = 0; i < 13; ++i) faceA.overlay[i] = i - 1;
                uint32_t faceW[48]{};
                faceA.PackWords(faceW);
                faceB.ParseWords(faceW);
                bool faceStoreOk =
                    g_faceStore != nullptr &&
                    kStoreTagFace == 0x4C585046u &&
                    faceW[0] == 0xFACE1234u && faceW[1] == 1u &&
                    faceW[2] == 20u && faceW[7] == 25u &&
                    faceW[11] == 1u && faceW[12] == 2u &&
                    faceW[13] == uint32_t(-1) && faceW[25] == 11u &&
                    faceW[26] == 0u && faceW[47] == 0u &&
                    faceB.token == faceA.token &&
                    faceB.present == faceA.present &&
                    faceB.isParent == faceA.isParent &&
                    faceB.eyeColour == faceA.eyeColour;
                if (faceStoreOk)
                    for (int i = 0; i < 6; ++i)
                        if (faceB.blend[i] != faceA.blend[i])
                            faceStoreOk = false;
                if (faceStoreOk)
                    for (int i = 0; i < 3; ++i)
                        if (faceB.blendMix[i] != faceA.blendMix[i])
                            faceStoreOk = false;
                if (faceStoreOk)
                    for (int i = 0; i < 13; ++i)
                        if (faceB.overlay[i] != faceA.overlay[i])
                            faceStoreOk = false;
                Check2(faceStoreOk);
                // Regression guard (2026-10-26 audit P1): the
                // Phase 0 agency and citation checks must leave the
                // player's real state untouched. The agency guard
                // compares the seven selection fields against the
                // stage 0 capture; dirty is deliberately not
                // compared here — it is a transient save-request
                // latch that legitimate boot work and the Run()
                // save drain may set or clear between the stage 1
                // restore and this late stage (the restore itself
                // assigned the captured prior value, recorded in
                // g_bootAgencyRestoreOk). The citation guard reads
                // the live value back through the getter.
                Check2(g_bootAgencyRestoreOk &&
                       AgencySelectionMatches(false));
                const int32_t guardCites = ScriptHook::invoke<int32_t>(
                    LxApi::PERSONA_GET, ped,
                    int32_t(LxApi::PF_CITATIONS));
                Check2(g_bootCitationsCaptured &&
                       g_bootCitationsRestoreOk &&
                       guardCites == g_bootCitations);
                // Regression (2026-10-27 audit P2, Finding 1):
                // the duty-store word parse validates the
                // UNSIGNED words before any signed conversion, so
                // a high-bit or all-ones word in an index field
                // lands on the fallback default instead of casting
                // negative past a one-sided check — under BOTH
                // agencyExplicit states (the explicit path is
                // where a poisoned selAgency used to be copied
                // into agency). The parse is pure: crafted words
                // only — the player's real record and settings
                // files are never touched. The valid-record terms
                // ride along: boundary values parse exactly, and
                // the loadout correction still clamps against the
                // parsed (post-explicit) agency.
                {
                    uint32_t dwBad[8]{};
                    dwBad[0] = 1; dwBad[1] = 0xFFFFFFFFu;
                    dwBad[2] = 0xFFFFFFFFu; dwBad[3] = 7; dwBad[4] = 0;
                    dwBad[5] = 0xFFFFFFFFu; dwBad[6] = 0xFFFFFFFFu;
                    dwBad[7] = 0xFFFFFFFFu;
                    const DutyParsed pBadOff = ParseDutyWords(dwBad);
                    Check2(pBadOff.agency == 0 && pBadOff.station == 4 &&
                           pBadOff.selAgency == 0 &&
                           pBadOff.loadoutIdx == 0 &&
                           pBadOff.snapshotState == 0 &&
                           !pBadOff.agencyExplicit && pBadOff.onDuty &&
                           pBadOff.evTotal == 7);
                    dwBad[4] = 1;
                    const DutyParsed pBadOn = ParseDutyWords(dwBad);
                    Check2(pBadOn.agencyExplicit && pBadOn.agency == 0 &&
                           pBadOn.selAgency == 0 && pBadOn.station == 4 &&
                           pBadOn.snapshotState == 0);
                    uint32_t dwHi[8]{};
                    dwHi[1] = 0x80000000u; dwHi[2] = 0x80000000u;
                    dwHi[5] = 0x80000000u; dwHi[7] = 0x80000000u;
                    const DutyParsed pHiOff = ParseDutyWords(dwHi);
                    Check2(pHiOff.agency == 0 && pHiOff.station == 4 &&
                           pHiOff.selAgency == 0 &&
                           pHiOff.snapshotState == 0 &&
                           !pHiOff.agencyExplicit);
                    dwHi[4] = 1;
                    const DutyParsed pHiOn = ParseDutyWords(dwHi);
                    Check2(pHiOn.agencyExplicit && pHiOn.agency == 0 &&
                           pHiOn.selAgency == 0);
                    uint32_t dwGood[8]{};
                    dwGood[0] = 1; dwGood[1] = 15; dwGood[2] = 10;
                    dwGood[3] = 42; dwGood[4] = 0; dwGood[5] = 9;
                    dwGood[6] = 0; dwGood[7] = 2;
                    const DutyParsed pGood = ParseDutyWords(dwGood);
                    uint32_t dwGoodX[8]{};
                    dwGoodX[1] = 3; dwGoodX[4] = 1; dwGoodX[5] = 0;
                    dwGoodX[6] = 4;
                    const DutyParsed pGoodX = ParseDutyWords(dwGoodX);
                    uint32_t dwCorr[8]{};
                    dwCorr[1] = 0; dwCorr[6] = 5;
                    const DutyParsed pCorr = ParseDutyWords(dwCorr);
                    Check2(pGood.agency == 15 && pGood.station == 10 &&
                           pGood.selAgency == 9 && pGood.loadoutIdx == 0 &&
                           pGood.snapshotState == 2 && pGood.onDuty &&
                           pGood.evTotal == 42 &&
                           pGoodX.agencyExplicit && pGoodX.agency == 0 &&
                           pGoodX.selAgency == 0 && pGoodX.loadoutIdx == 4 &&
                           pCorr.agency == 0 && pCorr.loadoutIdx == 0);
                }
                // Regression (2026-10-27 audit P2, Finding 2):
                // PERSONA_SET validates before assignment. Every
                // invalid write below must return 0 and leave the
                // field AND g_core.dirty untouched; the valid
                // boundary writes must apply (license 0 and 5 —
                // Revoked included — the flags at both values,
                // the counters at 0). The player's real record is
                // captured first and restored exactly afterwards
                // (the Phase 1 discipline), the captured dirty
                // flag put back once the restore is proven.
                {
                    const int32_t pvLicense = ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_GET, ped,
                        int32_t(LxApi::PF_LICENSE));
                    const int32_t pvWanted = ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_GET, ped,
                        int32_t(LxApi::PF_WANTED));
                    const int32_t pvCites = ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_GET, ped,
                        int32_t(LxApi::PF_CITATIONS));
                    const int32_t pvStops = ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_GET, ped,
                        int32_t(LxApi::PF_TIMES_STOPPED));
                    const int32_t pvIdent = ScriptHook::invoke<int32_t>(
                        LxApi::PERSONA_GET, ped,
                        int32_t(LxApi::PF_IDENTIFIED));
                    const bool pvDirty = g_core.dirty;
                    Check2(PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_LICENSE),
                                              -1, pvLicense) &&
                           PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_LICENSE),
                                              6, pvLicense));
                    Check2(PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_WANTED),
                                              2, pvWanted) &&
                           PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_WANTED),
                                              -1, pvWanted));
                    Check2(PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_IDENTIFIED),
                                              2, pvIdent) &&
                           PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_IDENTIFIED),
                                              -1, pvIdent));
                    Check2(PersonaSetRejected(ped,
                                              int32_t(LxApi::PF_CITATIONS),
                                              -1, pvCites));
                    Check2(PersonaSetRejected(
                        ped, int32_t(LxApi::PF_TIMES_STOPPED), -1, pvStops));
                    Check2(PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_LICENSE),
                                             0) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_LICENSE),
                                             5) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_WANTED),
                                             0) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_WANTED),
                                             1) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_IDENTIFIED),
                                             0) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_IDENTIFIED),
                                             1) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_CITATIONS),
                                             0) &&
                           PersonaSetApplies(ped,
                                             int32_t(LxApi::PF_TIMES_STOPPED),
                                             0));
                    const bool pvRestored =
                        PersonaSetApplies(ped, int32_t(LxApi::PF_LICENSE),
                                          pvLicense) &&
                        PersonaSetApplies(ped, int32_t(LxApi::PF_WANTED),
                                          pvWanted) &&
                        PersonaSetApplies(ped,
                                          int32_t(LxApi::PF_CITATIONS),
                                          pvCites) &&
                        PersonaSetApplies(ped,
                                          int32_t(LxApi::PF_TIMES_STOPPED),
                                          pvStops) &&
                        PersonaSetApplies(ped,
                                          int32_t(LxApi::PF_IDENTIFIED),
                                          pvIdent);
                    if (pvRestored) g_core.dirty = pvDirty;
                    Check2(pvRestored && g_core.dirty == pvDirty);
                }
                // Regression (2026-10-28 gameplay audit, G-01):
                // TmSceneSave refuses while a scene load is in
                // flight — a mid-load save used to persist the
                // spawned-so-far registry as the slot's newest
                // journal record (destroying the complete saved
                // scene) and to overwrite the g_tmRecs scratch
                // buffer the load tick was still reading. The
                // guard is the FIRST statement of TmSceneSave,
                // before TmInit and every store interaction, so
                // with the flag raised the only statements the
                // call can execute are the flag test, the refusal
                // Notify, and the return — provably no store
                // write and no registry access, which is what
                // makes this direct call safe against the
                // player's real scene slots. (Second layer: at
                // boot the registry can only hold save-skipped
                // owned dressing, so even a hypothetical
                // unguarded call would serialize zero records.)
                // The flag is plain TM state, not user data; it
                // is captured and restored exactly. The check
                // asserts the refusal disturbed nothing
                // observable: the slot's journal bookkeeping,
                // the in-flight load counters, and the placed
                // count all read exactly as before the call.
                {
                    const bool tmWasLoading = g_tm.loading;
                    const int32_t tmSlot = g_tm.sceneSlot;
                    const uint32_t tmSeq = g_tm.slotSeq[tmSlot];
                    const bool tmHas = g_tm.slotHas[tmSlot];
                    const int32_t tmCount = g_tm.slotCount[tmSlot];
                    const int32_t tmFile = g_tm.slotFile[tmSlot];
                    const int32_t tmLoadPos = g_tm.loadPos;
                    const int32_t tmLoadTotal = g_tm.loadTotal;
                    const int32_t tmPlaced = g_tm.placedCount;
                    g_tm.loading = true;
                    TmSceneSave();
                    const bool tmRefused =
                        g_tm.loading &&
                        g_tm.slotSeq[tmSlot] == tmSeq &&
                        g_tm.slotHas[tmSlot] == tmHas &&
                        g_tm.slotCount[tmSlot] == tmCount &&
                        g_tm.slotFile[tmSlot] == tmFile &&
                        g_tm.loadPos == tmLoadPos &&
                        g_tm.loadTotal == tmLoadTotal &&
                        g_tm.placedCount == tmPlaced;
                    g_tm.loading = tmWasLoading;
                    Check2(tmRefused && g_tm.loading == tmWasLoading);
                }
                // Regression (2026-10-28 gameplay audit, G-03):
                // TmSceneLoad refuses while a DUI checkpoint
                // deployment is mid-flight (stage 1) — the
                // load's clear cannot see the coming deployment,
                // and the deploy tick would have placed the
                // template into the half-loaded scene. The guard
                // is the FIRST statement of TmSceneLoad, before
                // TmInit and every store interaction, so with
                // the stage raised the only statements the call
                // can execute are the stage test, the refusal
                // Notify, and the return: no file read, no
                // TmClearSet, no load started — provably inert,
                // the same proof shape as the G-01 probe above.
                // (Second layer: a load writes no journal and
                // no saved data at all, so even a hypothetical
                // unguarded call could not damage the player's
                // scenes.) The stage is plain TM state, captured
                // and restored exactly; the check asserts the
                // refusal started nothing: no load in flight,
                // counters and placed count untouched.
                {
                    const int32_t chkWasStage = g_chk.stage;
                    const bool tmWasLoading2 = g_tm.loading;
                    const int32_t tmLoadPos2 = g_tm.loadPos;
                    const int32_t tmLoadTotal2 = g_tm.loadTotal;
                    const int32_t tmPlaced2 = g_tm.placedCount;
                    g_chk.stage = 1;
                    TmSceneLoad();
                    const bool tmLoadRefused =
                        !g_tm.loading &&
                        g_tm.loadPos == tmLoadPos2 &&
                        g_tm.loadTotal == tmLoadTotal2 &&
                        g_tm.placedCount == tmPlaced2;
                    g_chk.stage = chkWasStage;
                    Check2(tmLoadRefused &&
                           g_chk.stage == chkWasStage &&
                           g_tm.loading == tmWasLoading2);
                }
                // G-13 (2026-10-28): the custody upgrade
                // classification — the pure half of
                // CustodyUpgradeArrest, which the callout
                // Arrest verb, the pursuit claim and the
                // pursuit tick's custody gate now route
                // through. The matrix mirrors CustodyArrest's
                // own existing-entry guard: a detained entry
                // in a standing / movement state upgrades; a
                // detained entry in the transport / tackled
                // bookkeeping is blocked; an arrested base
                // already stands — including the tackle
                // shape (claims with the arrested base, state
                // tackled) and an arrested prisoner in
                // transport. The function reads only its two
                // int arguments — no entry, no native, no
                // state is touched, nothing is posted.
                Check2(CustodyArrestClassify(kCustDetained,
                                             kCustDetained) ==
                           kCustArrestUpgraded &&
                       CustodyArrestClassify(kCustDetained,
                                             kCustHeld) ==
                           kCustArrestUpgraded &&
                       CustodyArrestClassify(kCustDetained,
                                             kCustFollow) ==
                           kCustArrestUpgraded &&
                       CustodyArrestClassify(kCustDetained,
                                             kCustSeated) ==
                           kCustArrestUpgraded &&
                       CustodyArrestClassify(kCustDetained,
                                             kCustTransport) ==
                           kCustArrestBlocked &&
                       CustodyArrestClassify(kCustDetained,
                                             kCustTackled) ==
                           kCustArrestBlocked &&
                       CustodyArrestClassify(kCustArrested,
                                             kCustArrested) ==
                           kCustArrestAlready &&
                       CustodyArrestClassify(kCustArrested,
                                             kCustTackled) ==
                           kCustArrestAlready &&
                       CustodyArrestClassify(kCustArrested,
                                             kCustTransport) ==
                           kCustArrestAlready);
                // G-06/07 Gate D (2026-10-28): the reclaim
                // preference matrix — PersonaReclaimPick is the
                // pure half of PersonaEnsureSlot's lazy
                // reclamation, driven here on snapshot arrays:
                // a pool of live slots yields nothing (no live
                // slot is ever taken); a ready dead slot is
                // eligible; an unready dead slot is preferred
                // over it (pass 1 before pass 2); within a pass
                // the first slot wins; an unused slot is never
                // eligible even when its ped is gone; and with
                // every ped alive again the pick returns to
                // -1. The function reads only the three arrays
                // — no pool, no native, no state is touched.
                {
                    bool rkUsed[16], rkReady[16], rkExists[16];
                    for (int i = 0; i < 16; ++i) {
                        rkUsed[i] = true;
                        rkReady[i] = true;
                        rkExists[i] = true;
                    }
                    bool rkOk = PersonaReclaimPick(rkUsed, rkReady,
                                                   rkExists) == -1;
                    rkExists[4] = false; // one ready dead slot
                    rkOk = rkOk && PersonaReclaimPick(rkUsed, rkReady,
                                                      rkExists) == 4;
                    rkReady[7] = false;
                    rkExists[7] = false; // an unready dead slot joins
                    rkOk = rkOk && PersonaReclaimPick(rkUsed, rkReady,
                                                      rkExists) == 7;
                    rkReady[2] = false;
                    rkExists[2] = false; // earlier unready dead wins
                    rkOk = rkOk && PersonaReclaimPick(rkUsed, rkReady,
                                                      rkExists) == 2;
                    rkUsed[2] = false; // unused is never eligible
                    rkOk = rkOk && PersonaReclaimPick(rkUsed, rkReady,
                                                      rkExists) == 7;
                    for (int i = 0; i < 16; ++i) rkExists[i] = true;
                    rkOk = rkOk && PersonaReclaimPick(rkUsed, rkReady,
                                                      rkExists) == -1;
                    Check2(rkOk);
                }
                // G-09 (2026-10-28): the stop ticket's outcome
                // classification — StopTicketClassify is the pure
                // half of StopIssueTicketCore's confirmation
                // choice, driven here on tallies alone: every
                // offence filed is All, a proper subset is
                // Partial, none is None, and an impossible
                // over-tally classifies as None rather than
                // claiming a success. No filing is attempted and
                // no durable store is touched — the real
                // RecFileCitation path writes the player's
                // records and is exercised on hardware only.
                Check2(StopTicketClassify(3, 3) == kStopTicketAll &&
                       StopTicketClassify(3, 2) ==
                           kStopTicketPartial &&
                       StopTicketClassify(3, 1) ==
                           kStopTicketPartial &&
                       StopTicketClassify(3, 0) == kStopTicketNone &&
                       StopTicketClassify(1, 1) == kStopTicketAll &&
                       StopTicketClassify(1, 0) == kStopTicketNone);
                // Flee/compliance replacement (2026-10-30):
                // ScenarioClassify is the pure half of the
                // scenario resolution — conditions in, outcome
                // out, no dice anywhere in it: the shoot gate
                // in its reconciled formula
                // (carries ∧ (¬licensed ∨ wanted)) fires on
                // the carry leg alone and on the wanted leg
                // (licensed or not); a licensed carrier on a
                // clean stop classifies to the residual like
                // anyone else; wanted without a firearm is
                // the deterministic flee-by-car; clean and
                // unarmed is the residual too.
                Check2(ScenarioClassify(false, false, false) ==
                           kScenarioComply &&
                       ScenarioClassify(true, false, false) ==
                           kScenarioFleeVeh &&
                       ScenarioClassify(false, true, true) ==
                           kScenarioComply &&
                       ScenarioClassify(false, true, false) ==
                           kScenarioShoot &&
                       ScenarioClassify(true, true, true) ==
                           kScenarioShoot &&
                       ScenarioClassify(true, true, false) ==
                           kScenarioShoot &&
                       ScenarioClassify(true, false, true) ==
                           kScenarioFleeVeh);
                // The residual draw's bands (the INVENTED 3%,
                // split 2.4 car / 0.6 foot, per-mille): the
                // band edges classify exactly — 0..23 flee by
                // car, 24..29 flee on foot, 30..999 comply.
                // The draw itself is not testable and carries
                // no check; the bands are.
                Check2(ScenarioResidualOutcome(0) ==
                           kScenarioFleeVeh &&
                       ScenarioResidualOutcome(23) ==
                           kScenarioFleeVeh &&
                       ScenarioResidualOutcome(24) ==
                           kScenarioFleeFoot &&
                       ScenarioResidualOutcome(29) ==
                           kScenarioFleeFoot &&
                       ScenarioResidualOutcome(30) ==
                           kScenarioComply &&
                       ScenarioResidualOutcome(999) ==
                           kScenarioComply);
                // The post-gate split's bands + StarkillerVv's
                // shape rule: the car share is the named
                // constant and reads > 50 by construction;
                // below it the car branch, the next slice the
                // foot branch, the remainder the standoff.
                Check2(kShootCarSharePct > 50 &&
                       ScenarioShootBranch(0) == kShootBranchCar &&
                       ScenarioShootBranch(kShootCarSharePct - 1) ==
                           kShootBranchCar &&
                       ScenarioShootBranch(kShootCarSharePct) ==
                           kShootBranchFoot &&
                       ScenarioShootBranch(kShootCarSharePct +
                                           kShootFootSharePct - 1) ==
                           kShootBranchFoot &&
                       ScenarioShootBranch(kShootCarSharePct +
                                           kShootFootSharePct) ==
                           kShootBranchStandoff &&
                       ScenarioShootBranch(99) ==
                           kShootBranchStandoff);
                // The firearm seed traits (the design
                // addition's generation rule): carrying reads
                // the carry residue (seed 5 carries, seed 6
                // does not, seed 0 never); the licence reads
                // the wanted residue — seed 5 (carry class,
                // not wanted class) is licensed, seed 77
                // (both residues: 77 % 8 = 5, 77 % 11 = 0) is
                // the unlicensed carrier, and a non-carrier
                // holds no licence whatever his class.
                Check2(PersonaSeedCarries(5) &&
                       !PersonaSeedCarries(6) &&
                       !PersonaSeedCarries(0) &&
                       PersonaSeedFirearmLicensed(5) &&
                       PersonaSeedCarries(77) &&
                       !PersonaSeedFirearmLicensed(77) &&
                       !PersonaSeedFirearmLicensed(6));
                // Illegal-carry discovery (2026-10-30):
                // FriskFirearmFind is the pure half of
                // StopFrisk's truth-find branch — trait
                // values and the roll's outcome in, decision
                // out, no natives: the truth-find fires only
                // for an unlicensed carrier on a successful
                // roll; a failed roll finds nothing whatever
                // the traits; a non-carrier never
                // truth-finds; a licensed carrier's
                // successful roll stays the shipped random
                // draw (no truth-find). This table is also
                // the log marker's exclusivity proof at the
                // decision level: firearm=unlicensed is
                // reachable only through the (1, 0, true)
                // cell.
                Check2(FriskFirearmFind(1, 0, true) &&
                       !FriskFirearmFind(1, 0, false) &&
                       !FriskFirearmFind(0, 0, true) &&
                       !FriskFirearmFind(0, 1, true) &&
                       !FriskFirearmFind(1, 1, true));
                // F5 remedy (2026-10-30): the flee-exit
                // gate both exit supervisors share — the
                // decision over synthetic beat inputs, no
                // natives: seated inside the window waits;
                // a confirmed exit issues the flee (and
                // still does past the deadline — the poll
                // saw him out); the window expiring seated
                // issues it degraded; death / disappearance
                // stops it; and a custody claim stops it on
                // EVERY beat — over a confirmed exit, over
                // the expiry — so no flee is reachable past
                // an arrest.
                Check2(FleeExitGate(true, false, false, 0,
                                    3500) == kExitGateWait &&
                       FleeExitGate(true, false, false, 3499,
                                    3500) == kExitGateWait &&
                       FleeExitGate(true, false, true, 10,
                                    3500) == kExitGateFlee &&
                       FleeExitGate(true, false, true, 99999,
                                    3500) == kExitGateFlee &&
                       FleeExitGate(true, false, false, 3500,
                                    3500) ==
                           kExitGateFleeLate &&
                       FleeExitGate(false, false, true, 10,
                                    3500) == kExitGateStop &&
                       FleeExitGate(true, true, true, 10,
                                    3500) == kExitGateStop &&
                       FleeExitGate(true, true, false, 99999,
                                    3500) == kExitGateStop);
                // Report: capture the boot results for the file
                // writer (the writer adds the DLS memory backend's
                // live rows; Run() writes the file again when they
                // change).
                g_testReport.passed = passed;
                g_testReport.failed = failed;
                g_testReport.p1Fail = p1Failed != 0;
                g_testReport.p2Fail = p2Failed != 0;
                g_testReport.tablesOk = agenciesOk && totalLoadouts == 30;
                g_testReport.totalLoadouts = totalLoadouts;
                g_testReport.snapModel = a.model;
                g_testReport.compChecked = compChecked;
                g_testReport.weaponCount = a.weaponCount;
                g_testReport.health = a.health;
                g_testReport.snapOk = snapOk;
                g_testReport.menuOk = menuOk;
                g_testReport.embLights = embPolice.lightCount;
                g_testReport.embS2 = embPolice.stages[1].itemCount;
                g_testReport.embS3 = embPolice.stages[3].applyDefaultSiren;
                g_testReport.embValid = embPolice.valid;
                g_testReport.parsedItems = parsedDls.stages[1].itemCount;
                g_testReport.parsedDormant = parsedDls.dormantModes;
                g_testReport.parseOk = dlsParseOk;
                g_testReport.cycleSlot1 = parsedDls2.stages[2].itemCount;
                g_testReport.finPhases = finPhaseTotal;
                g_testReport.finSteady = finSteadyTotal;
                g_testReport.finOk = finParseOk;
                g_testReport.cycleHandover =
                    parsedDls2.stages[1].applyDefaultSiren;
                g_testReport.cycleOk = dlsParse2Ok;
                g_testReport.sheriffSrc = dlsSrc;
                g_testReport.sheriffOk = sheriffCfg != nullptr;
                g_testReport.garageStations = garageStations;
                g_testReport.dutyVehTotal = dutyVehTotal;
                g_testReport.dutyVehOk = dutyVehOk;
                g_testReport.snowOk = snowOk;
                g_testReport.pointsOk = pointsOk;
                g_testReport.spawnOk = spawnOk;
                g_testReport.rosterOk = rosterOk;
                g_testReport.presetOk = presetOk;
                g_testReport.uniformOk = uniformOk;
                g_testReport.parkedOk = parkedOk;
                g_testReport.lockerOk = lockerOk;
                g_testReport.presetCount = presetCount;
                g_testReport.lockerRows = LockerMenuRowCount();
                g_testReport.personaPullOk = personaPullOk;
                g_testReport.tmValid = TmValidCount();
                g_testReport.tmCatOk = tmCatOk;
                g_testReport.tmSceneOk = tmSceneOk;
                g_testReport.duiProps = chkOut.props;
                g_testReport.duiDropped = chkOut.dropped;
                g_testReport.duiTplOk = chkOut.tplOk;
                g_testReport.duiAnchorOk = chkOut.anchorOk;
                g_testReport.duiIncidOk = chkOut.incidOk;
                g_testReport.duiCleanOk = chkOut.cleanOk;
                g_testReport.duiHomeOk = chkOut.homeOk;
                g_testReport.clCharges = kClChargeCount;
                g_testReport.clCitations = kClCitationCount;
                g_testReport.clPatItems = kClPatItemCount;
                g_testReport.clVehItems = kClVehItemCount;
                g_testReport.clTablesOk = clTablesOk;
                g_testReport.clRecordsOk = clRecordsOk;
                g_testReport.clMapOk = clMapOk;
                g_testReport.toolsStoreOk = toolsStoreOk;
                g_testReport.toolsAlprOk = toolsAlprOk;
                g_testReport.toolsRadarOk = toolsRadarOk;
                g_testReport.custodyDropOk = custodyDropOk;
                g_testReport.custodyArrOk = custodyArrOk;
                g_testReport.custodyModelOk = custodyModelOk;
                g_testReport.custodyPresOk = custodyPresOk;
                g_testReport.custodyTxOk = custodyTxOk;
                g_testReport.coTableOk = coTableOk;
                g_testReport.coStoreOk = coStoreOk;
                g_testReport.coMachineOk = coMachineOk;
                g_testReport.coMgrOk = coMgrOk;
                g_testReport.coChoreoTestOk = coChoreoOk;
                g_testReport.coChoreoMachineOk = coChoreoMachineOk;
                g_testReport.bkMatrixOk = bkMatrixOk;
                g_testReport.bkRegistryOk = bkRegistryOk;
                g_testReport.bkPickOk = bkPickOk;
                g_testReport.bkPanicOk = bkPanicOk;
                g_testReport.bkAutoPanicOk = bkAutoPanicOk;
                g_testReport.bkEmsHospOk = bkEmsHospOk;
                g_testReport.bkEmsPatientsOk = bkEmsPatientsOk;
                g_testReport.bkEmsComposeOk = bkEmsComposeOk;
                g_testReport.puLatchOk = puLatchOk;
                g_testReport.puPhaseOk = puPhaseOk;
                g_testReport.puT2Ok = puT2Ok;
                g_testReport.puLevelOk = puLevelOk;
                g_testReport.puDeployOk = puDeployOk;
                g_testReport.welcomeOk = welcomeOk;
                g_testReport.welcomeElems = welcomeElems;
                g_testReport.welcomeCensus = welcomeCensus;
                g_testReport.doorLockOk = doorLockOk;
                g_testReport.doorCellOk = doorCellOk;
                g_testReport.doorFanOk = doorFanOk;
                g_testReport.doorSplitOk = doorSplitOk;
                g_testReport.headlightOk = headlightOk;
                g_testReport.svcPinsOk = svcPinsOk;
                g_testReport.storeTagsOk = storeTagsOk;
                g_testReport.faceStoreOk = faceStoreOk;
                g_testReport.doorCount = kDoorModelCount;
                g_testReport.stApiVersion = stApiVersion;
                g_testReport.stSetAgency = stSetAgency;
                g_testReport.stGetAgency = stGetAgency;
                g_testReport.stEnsure = stEnsure;
                g_testReport.stLicense = stLicense;
                g_testReport.stSetCites = stSetCites;
                g_testReport.stGetCites = stGetCites;
                g_testReport.stAgencyEvent = stAgencyEvent;
                g_testReport.stAgencyVal = stAgencyVal;
                g_testReport.stEnsureSlot = stEnsureSlot;
                g_testReport.stLicenseVal = stLicenseVal;
                g_testReportReady = true;
                WriteSelfTestFile();
                Notify(failed || p1Failed || p2Failed
                           ? "LSPDNX self-test: FAILED (see selftest.txt)"
                           : "LSPDNX self-test: PASS");
                stage = 4;
                break;
            }
            default: break;
        }
    }


// Compose selftest.txt from the captured boot results plus the DLS
// memory backend's live rows (scan state, found table anchor, the
void WriteSelfTestFile() {
    if (!g_testReportReady) return;
    const TestReport& t = g_testReport;
    ReportBuf r;
    r.Add("LSPDNX self-test (phase 2)\npassed=");
    r.Num(int32_t(t.passed));
    r.Add("\nfailed=");
    r.Num(int32_t(t.failed));
    // Stage 0-2 checks, one line each — until now these counted
    // into passed/failed with no printed line at all, so a
    // failure was invisible in this file (section 21.6's flag).
    r.Add("\nPHASE0 api version ");
    r.Add(t.stApiVersion ? "OK" : "FAIL");
    r.Add("\nPHASE0 api setagency ");
    r.Add(t.stSetAgency ? "OK" : "FAIL");
    r.Add("\nPHASE0 agency get=");
    r.Num(t.stAgencyVal);
    r.Add(" ");
    r.Add(t.stGetAgency ? "OK" : "FAIL");
    r.Add("\nPHASE0 agency event=");
    r.Add(t.stAgencyEvent < 0 ? "na"
                              : (t.stAgencyEvent ? "seen" : "missing"));
    r.Add(" ");
    r.Add(t.stAgencyEvent != 0 ? "OK" : "FAIL");
    r.Add("\nPHASE0 persona ensure=");
    r.Num(t.stEnsureSlot);
    r.Add(" ");
    r.Add(t.stEnsure ? "OK" : "FAIL");
    r.Add("\nPHASE0 persona license=");
    r.Num(t.stLicenseVal);
    r.Add(" ");
    r.Add(t.stLicense ? "OK" : "FAIL");
    r.Add("\nPHASE0 persona setcites ");
    r.Add(t.stSetCites ? "OK" : "FAIL");
    r.Add("\nPHASE0 persona getcites ");
    r.Add(t.stGetCites ? "OK" : "FAIL");
    r.Add("\nPHASE0 welcome panel=");
    r.Num(t.welcomeElems);
    r.Add(" rows=7 life=30000 census=");
    r.Num(t.welcomeCensus);
    r.Add(" ");
    r.Add(t.welcomeOk ? "OK" : "FAIL");
    r.Add("\nPHASE1 tables agencies=16 loadouts=");
    r.Num(t.totalLoadouts);
    r.Add(" stations=11 inventories=5 ");
    r.Add(t.tablesOk ? "OK" : "FAIL");
    r.Add("\nPHASE1 snapshot model=");
    r.Hex(t.snapModel);
    r.Add(" comps=");
    r.Num(t.compChecked);
    r.Add(" weapons=");
    r.Num(t.weaponCount);
    r.Add(" health=");
    r.Num(t.health);
    r.Add(" roundtrip ");
    r.Add(t.snapOk ? "OK" : "FAIL");
    r.Add("\nPHASE1 menu rows=4 ");
    r.Add(t.menuOk ? "OK" : "FAIL");
    r.Add("\nPHASE1 boot duty: ");
    r.Add(g_core.bootDuty ? "persisted=on -> recovered/off"
                          : "persisted=off");
    r.Add("\nPHASE1 mp maps: ON_ENTER_MP ");
    r.Add(g_mrpdMpRan ? "ran" : "not run");
    r.Add("\nPHASE2 dls police lights=");
    r.Num(t.embLights);
    r.Add(" s2items=");
    r.Num(t.embS2);
    r.Add(" s3siren=");
    r.Num(t.embS3 ? 1 : 0);
    r.Add(" ");
    r.Add(t.embValid ? "OK" : "FAIL");
    r.Add("\nPHASE2 dls parser items=");
    r.Num(t.parsedItems);
    r.Add(" dormant=");
    r.Num(t.parsedDormant);
    r.Add(" ");
    r.Add(t.parseOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 dls cycle slot1 items=");
    r.Num(t.cycleSlot1);
    r.Add(" slot2 handover=");
    r.Num(t.cycleHandover ? 1 : 0);
    r.Add(" ");
    r.Add(t.cycleOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 dls final phases=");
    r.Num(t.finPhases);
    r.Add(" steady0=");
    r.Num(t.finSteady);
    r.Add(" ");
    r.Add(t.finOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 dls sheriff src=");
    r.Num(t.sheriffSrc);
    r.Add(" ");
    r.Add(t.sheriffOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 garage stations=");
    r.Num(t.garageStations);
    r.Add("\nPHASE4 duty points=11 ");
    r.Add(t.pointsOk && t.spawnOk && t.rosterOk ? "OK" : "FAIL");
    r.Add("\nPHASE4 vehicles total=");
    r.Num(t.dutyVehTotal);
    r.Add(" snowlast ");
    r.Add(t.snowOk ? "OK" : "FAIL");
    r.Add(" ");
    r.Add(t.dutyVehOk ? "OK" : "FAIL");
    r.Add("\nPHASE4 locker rows=");
    r.Num(t.lockerRows);
    r.Add(" presets=");
    r.Num(t.presetCount);
    r.Add(" uniforms=");
    r.Num(kUniformCount);
    r.Add(" parked=");
    r.Num(kParkedOutfitEntryCount);
    r.Add(" ");
    r.Add(t.lockerOk && t.presetOk && t.uniformOk && t.parkedOk
              ? "OK"
              : "FAIL");
    r.Add("\nPHASE1 facestore tag=LXP15 words=48 ");
    r.Add(t.faceStoreOk ? "OK" : "FAIL");
    r.Add("\nPHASE5 traffic catalog=48 valid=");
    r.Num(t.tmValid);
    r.Add(" ");
    r.Add(t.tmCatOk ? "OK" : "FAIL");
    r.Add("\nPHASE5 traffic scene roundtrip ");
    r.Add(t.tmSceneOk ? "OK" : "FAIL");
    r.Add(" slots=4 cap=250");
    r.Add("\nPHASE5 dui templates props=");
    r.Num(t.duiProps);
    r.Add(" dropped=");
    r.Num(t.duiDropped);
    r.Add(" ");
    r.Add(t.duiTplOk ? "OK" : "FAIL");
    r.Add("\nPHASE5 dui anchor ");
    r.Add(t.duiAnchorOk ? "OK" : "FAIL");
    r.Add(" incidence ");
    r.Add(t.duiIncidOk ? "OK" : "FAIL");
    r.Add(" cleanup ");
    r.Add(t.duiCleanOk ? "OK" : "FAIL");
    r.Add(" homes ");
    r.Add(t.duiHomeOk ? "OK" : "FAIL");
    r.Add("\nPHASE6 computelink charges=");
    r.Num(t.clCharges);
    r.Add(" groups=22 citations=");
    r.Num(t.clCitations);
    r.Add(" groups=9 ");
    r.Add(t.clTablesOk ? "OK" : "FAIL");
    r.Add("\nPHASE6 computelink items pat=");
    r.Num(t.clPatItems);
    r.Add(" veh=");
    r.Num(t.clVehItems);
    r.Add(" ");
    r.Add(t.clTablesOk ? "OK" : "FAIL");
    r.Add("\nPHASE6 records roundtrip ");
    r.Add(t.clRecordsOk ? "OK" : "FAIL");
    r.Add(" persons=40 cases=48");
    r.Add("\nPHASE6 computelink map19=15 ");
    r.Add(t.clMapOk ? "OK" : "FAIL");
    r.Add("\nPHASE7 tools settings roundtrip ");
    r.Add(t.toolsStoreOk ? "OK" : "FAIL");
    r.Add("\nPHASE7 tools alpr consult ");
    r.Add(t.toolsAlprOk ? "OK" : "FAIL");
    r.Add("\nPHASE7 tools radar zones ");
    r.Add(t.toolsRadarOk ? "OK" : "FAIL");
    r.Add("\nPHASE8 custody dropoffs ");
    r.Add(t.custodyDropOk ? "OK" : "FAIL");
    r.Add(" count=5 mrpd=479.84,-1021.21,27.59");
    r.Add("\nPHASE8 custody arrests roundtrip ");
    r.Add(t.custodyArrOk ? "OK" : "FAIL");
    r.Add("\nPHASE8 custody transport models ");
    r.Add(t.custodyModelOk ? "OK" : "FAIL");
    r.Add("\nPHASE8 custody transport reliability ");
    r.Add(t.custodyTxOk ? "OK" : "FAIL");
    r.Add(" blip=entity wd=18s reroutes=2 fallback=25m cancel=row");
    r.Add("\nPHASE8 custody presentation ");
    r.Add(t.custodyPresOk ? "OK" : "FAIL");
    r.Add(" task=0 props=2 busy=standing cuffs=manual");
    r.Add("\nPHASE9 callouts t1=");
    r.Num(t.coT1);
    r.Add(" t15=");
    r.Num(t.coT15);
    r.Add(" t2=");
    r.Num(t.coT2);
    r.Add(" t3=");
    r.Num(t.coT3);
    r.Add(" t4=");
    r.Num(t.coT4);
    r.Add(" arch=");
    for (int32_t a = 0; a < 8; ++a) {
        if (a) r.Add("/");
        r.Num(t.coArch[a]);
    }
    r.Add(" ");
    r.Add(t.coTableOk ? "OK" : "FAIL");
    r.Add("\nPHASE9 callouts store roundtrip ");
    r.Add(t.coStoreOk ? "OK" : "FAIL");
    r.Add("\nPHASE9 callouts machine dryrun ");
    r.Add(t.coMachineOk ? "OK" : "FAIL");
    r.Add("\nPHASE9 callout manager rows=");
    r.Num(t.coMgrRows);
    r.Add(" locked=");
    r.Num(t.coMgrLocked);
    r.Add(" ");
    r.Add(t.coMgrOk ? "OK" : "FAIL");
    r.Add("\nPHASE9 callout choreo sheets=");
    r.Num(t.coChoreoSheets);
    r.Add(" sync=");
    r.Num(t.coChoreoSync);
    r.Add(" ");
    r.Add(t.coChoreoTestOk ? "OK" : "FAIL");
    r.Add(" machine ");
    r.Add(t.coChoreoMachineOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 backup matrix ");
    r.Add(t.bkMatrixOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 backup registry dryrun ");
    r.Add(t.bkRegistryOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 backup region pick ");
    r.Add(t.bkPickOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 panic weapons=");
    r.Num(t.bkPanicWeapons);
    r.Add(" ignored=");
    r.Num(t.bkPanicIgnored);
    r.Add(" ");
    r.Add(t.bkPanicOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 autopanic machine ");
    r.Add(t.bkAutoPanicOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 ems hospitals=");
    r.Num(t.bkEmsHospitals);
    r.Add(" ");
    r.Add(t.bkEmsHospOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 ems patients registry ");
    r.Add(t.bkEmsPatientsOk ? "OK" : "FAIL");
    r.Add("\nPHASE10 ems compose ");
    r.Add(t.bkEmsComposeOk ? "OK" : "FAIL");
    r.Add("\nPHASE11 pursuit latch ");
    r.Add(t.puLatchOk ? "OK" : "FAIL");
    r.Add("\nPHASE11 pursuit phases ");
    r.Add(t.puPhaseOk ? "OK" : "FAIL");
    r.Add("\nPHASE11 pursuit t2=");
    r.Num(t.puT2);
    r.Add(" ");
    r.Add(t.puT2Ok ? "OK" : "FAIL");
    r.Add("\nPHASE11 pursuit levels ");
    r.Add(t.puLevelOk ? "OK" : "FAIL");
    r.Add("\nPHASE11 pursuit deploy ");
    r.Add(t.puDeployOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 dlsmem scan=");
    r.Add(!g_dlsMem.finished ? "running"
                              : g_dlsMem.found ? "found" : "notfound");
    r.Add(" blocks=");
    r.Num(g_dmBlockCount);
    if (g_dlsMem.finished) {
        r.Add(" ms=");
        r.Num(g_dlsMem.scanMs);
        r.Add(" early=");
        r.Num(g_dlsMem.scanEarly ? 1 : 0);
    }
    r.Add(" rej=");
    r.Num(g_dlsMem.scanRejects);
    if (g_dlsMem.found) {
        r.Add(" tbl=");
        r.Num(g_dlsMem.anchorId);
        r.Add("@");
        r.Hex64(g_dlsMem.anchorBlock);
    }
    r.Add("\nPHASE2 dlsmem id=");
    if (g_dlsMem.apActive) r.Num(g_dlsMem.apId); else r.Add("-");
    r.Add(" stage=");
    if (g_dlsMem.apActive) r.Num(g_dlsMem.apStage); else r.Add("-");
    r.Add(" applies=");
    r.Num(g_dlsMem.applies);
    r.Add(" restores=");
    r.Num(g_dlsMem.restores);
    r.Add(" vfail=");
    r.Num(g_dlsMem.verifyFails);
    r.Add(" ");
    r.Add(g_dlsMem.restoreFailed ? "RESTOREFAIL" : "OK");
    r.Add(" rate=");
    r.Num(DlsMemActiveRate());
    r.Add("\nPHASE3 cpstore dist=");
    r.Num(CpFollowDistValue());
    r.Add(" style=");
    r.Add(CpFollowStyleName());
    r.Add(" mimic=");
    r.Add(CpMimicLeft() ? "Left" : "Right");
    r.Add(" repos=");
    r.Add(CpReposBehind() ? "BehindMe" : "NewSpot");
    r.Add(" saved=");
    r.Add(g_cpStore && g_cpStore->hadRecord ? "yes" : "no");
    // Persona hookup (section 16): pull= is the boot round-trip
    // of the pullable flag through LSPDNX14 + PF_PULLABLE; the
    // pool counters are LIVE at write time — stops= is the
    // pool-wide TimesStopped sum (one per arrived stop),
    // unpullable= counts records currently flagged off, and
    // cites= is the pool-wide Citations sum (one per walk-up
    // ticket issued, section 17).
    r.Add("\nPHASE3 persona pull=");
    r.Add(t.personaPullOk ? "OK" : "FAIL");
    int32_t poolUsed = 0, poolStops = 0, poolUnpull = 0, poolCites = 0;
    for (const auto& pr : g_core.personas) {
        if (!pr.used) continue;
        ++poolUsed;
        poolStops += pr.timesStopped;
        poolCites += pr.citations;
        if (!pr.pullable) ++poolUnpull;
    }
    r.Add(" used=");
    r.Num(poolUsed);
    r.Add(" stops=");
    r.Num(poolStops);
    r.Add(" unpullable=");
    r.Num(poolUnpull);
    r.Add(" cites=");
    r.Num(poolCites);
    r.Add("\nPHASE1 doorlock catalog=");
    r.Num(t.doorCount);
    r.Add(" sorted unique ");
    r.Add(t.doorLockOk ? "OK" : "FAIL");
    r.Add("\nPHASE1 doorlock fixes cell=");
    r.Add(t.doorCellOk ? "OK" : "FAIL");
    r.Add(" fan=");
    r.Add(t.doorFanOk ? "OK" : "FAIL");
    r.Add(" split=");
    r.Add(t.doorSplitOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 headlight probes lights/set/beam ");
    r.Add(t.headlightOk ? "OK" : "FAIL");
    r.Add("\nPHASE3 service watchdog wd=18000 prog=5 reloc=2 "
          "backstop=120000 ");
    r.Add(t.svcPinsOk ? "OK" : "FAIL");
    r.Add("\nPHASE1 stores tags=15 LXP1-LXP15 ");
    r.Add(t.storeTagsOk ? "OK" : "FAIL");
    r.Add("\nPHASE2 ");
    r.Add(t.p2Fail ? "FAIL" : "PASS");
    r.Add("\nPHASE1 ");
    r.Add(t.p1Fail ? "FAIL" : "PASS");
    r.Add("\n");
    if (r.overflowed) {
        // A clipped report must say so in the file instead of ending
        // mid-line (the 640-byte era clipped the PASS tail silently):
        // sacrifice the tail bytes for a loud marker. With the 2048
        // buffer this is a tripwire, not an expected path.
        const char* mark = "TRUNCATED\n";
        const int markLen = 10;
        r.len = int(sizeof(r.buf)) - 1 - markLen;
        for (int i = 0; i < markLen; ++i) r.buf[r.len++] = mark[i];
        r.buf[r.len] = '\0';
    }
    (void)scriptSaveFile("selftest.txt", r.buf, size_t(r.len));
}
