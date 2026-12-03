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
#include "megaphone.h"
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
// plus the DLS memory backend's LIVE rows, and Run() rewrites the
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

// Behaviour fix 5: string equality for the presentation
// anim table's boot pins (the battery compares the pure
// table's dict / clip outputs against the cited pairs).
static bool CoAnimStrEq(const char* a, const char* b) {
    if (!a || !b) return a == b;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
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
                // 29 = Megaphone (2026-11-09), the main menu's
                // last page: pinned by its family + row-count
                // terms only, NOT by MenuPageInMenu(29) — that
                // answer is family-gated on the open page (the
                // duty flow, family 4, at boot), false by
                // design here, the page-14 reasoning above.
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
                const bool menuOk = kMenuPageCount == 30 &&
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
                                    MenuFamilyOf(29) == 0 &&
                                    MegaphoneRowCount() == 8 &&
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
                // Phase 2: DLS is the only lighting system. Boot
                // presence only (slimmed 2026-11-08, StarkillerVv's
                // call: the deterministic DLS batteries — the
                // 14-config corpus, the parser fixtures and edge
                // forms, the compose/Stanier blocks, the forcer
                // and siren-step decision batteries — no longer
                // run at boot; they froze the game when the boot
                // load ran in the world (bisects C/D/E), and they
                // now run host-side as part of the build, in
                // tools/host-suite, with their results in the
                // build report. What stays here: the embedded
                // default exists, one parser smoke over the
                // embedded police text, and the sheriff resolve —
                // plus the garage table's sanity, which stands
                // below (9 of 11 stations carry a garage or a spawn
                // position; beaverRanger/prison carry neither).
                DlsCfg embPolice;
                const DlsFleetModel* policeFm = DlsFleetFor("police");
                if (policeFm) BuildEmbeddedDls(*policeFm, embPolice);
                Check2(embPolice.valid && embPolice.lightCount == 20);
                DlsCfg parsedDls;
                size_t embTextLen = 0;
                const char* embText =
                    DlsEmbeddedTextFor("police", embTextLen);
                const bool dlsParseOk =
                    embText &&
                    ParseDlsText(embText, embTextLen, "police",
                                 parsedDls);
                Check2(dlsParseOk && parsedDls.valid);
                int32_t dlsSrc = 0, dlsSel = 0;
                const DlsCfg* sheriffCfg =
                    DlsResolve(0x9BAA707Cu, dlsSrc, dlsSel);
                Check2(sheriffCfg != nullptr &&
                       (dlsSrc == 1 || dlsSrc == 2));
                // Garage bike (2026-11-15): policeb resolves to
                // a DLS config — the roster lists it and the
                // config is there to light it, so the selector
                // can preview and Take it. Source 1 = SD
                // dls-policeb.xml, 2 = embedded default; the
                // setting is 6 ("policebike").
                int32_t pbSrc = 0, pbSel = 0;
                const DlsCfg* policebCfg =
                    DlsResolve(0xFDEFAEC3u, pbSrc, pbSel);
                Check2(policebCfg != nullptr &&
                       (pbSrc == 1 || pbSrc == 2) &&
                       DlsSettingIdForModel("policeb") == 6);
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
                // FEED-Q (2026-11-15): the stacking feed
                // queue's pure ring (core.cpp). The first
                // line posts now; a burst queues in FIFO
                // order; the drain holds a full 2 s between
                // posts; a full queue drops the OLDEST line
                // and hands its text back for the log note.
                {
                    FeedQueue fq = {};
                    char drop[FeedQueue::kTextCap];
                    char out[FeedQueue::kTextCap];
                    bool fqOk =
                        FeedQueueOffer(fq, "one", 0, drop) ==
                            kFeedPostNow &&
                        FeedQueueOffer(fq, "two", 100, drop) ==
                            kFeedQueued &&
                        FeedQueueOffer(fq, "three", 200, drop) ==
                            kFeedQueued &&
                        !FeedQueueTake(fq, 1999, out) &&
                        FeedQueueTake(fq, 2000, out) &&
                        XmlStrEq(out, "two");
                    FeedQueueOffer(fq, "four", 2100, drop);
                    FeedQueueOffer(fq, "five", 2200, drop);
                    FeedQueueOffer(fq, "six", 2300, drop);
                    FeedQueueOffer(fq, "seven", 2400, drop);
                    FeedQueueOffer(fq, "eight", 2500, drop);
                    fqOk = fqOk && fq.count == 6 &&
                           FeedQueueOffer(fq, "nine", 2600,
                                          drop) ==
                               kFeedQueuedDropped &&
                           XmlStrEq(drop, "three") &&
                           FeedQueueTake(fq, 4600, out) &&
                           XmlStrEq(out, "four");
                    Check2(fqOk);
                }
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
                        DlsPinCacheHit(0x1000, 0x2000, &embPolice,
                                       1, 13, 0x2000, &embPolice,
                                       1, 13) &&
                        !DlsPinCacheHit(0, 0x2000, &embPolice, 1,
                                        13, 0x2000, &embPolice, 1,
                                        13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &embPolice,
                                        1, 13, 0x3000, &embPolice,
                                        1, 13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &embPolice,
                                        1, 13, 0x2000, &otherCfg,
                                        1, 13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &embPolice,
                                        1, 13, 0x2000, &embPolice,
                                        2, 13) &&
                        !DlsPinCacheHit(0x1000, 0x2000, &embPolice,
                                        1, 13, 0x2000, &embPolice,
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
                // policeb (0xFDEFAEC3, "Police Biker") rides at
                // index 6, pinned 2026-11-15: the garage bike
                // must never silently drop from the roster.
                bool rosterOk = kSceneRoster.count == 18 &&
                                kSceneRoster.items != nullptr &&
                                kSceneRoster.items[0].model ==
                                    0x79FBB0C5u &&
                                kSceneRoster.items[3].model ==
                                    0x8A63C7B9u &&
                                kSceneRoster.items[6].model ==
                                    0xFDEFAEC3u;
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
                // (original-era), restored 2026-10-19 and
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
                for (int32_t i = 0;
                     i < int32_t(sizeof(kClOffenceCitation) /
                                 sizeof(kClOffenceCitation[0]));
                     ++i) {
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
                // Prep 7 (kneel / sit / get up): the posture
                // gate matrix over every custody state and the
                // anim table's shape (pure checks).
                const bool custodyPostureOk = CustodyPostureSelfTest();
                Check2(custodyPostureOk);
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
                // PUR-02: the multi-suspect slot decisions —
                // the cap/custody match, the free-slot pick
                // and the D3 primary handover rule, over
                // local arrays (no live pursuit, no natives).
                const bool puMultiOk = PursuitMultiSelfTest();
                Check2(puMultiOk);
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
                // SirenEditor bridge (protocol v1.1), provider
                // half: the pure battery (hash literals against
                // an FNV-1a-64 recompute, the expansion table,
                // the text verdicts, and amendment 1's backup
                // filename form + confirmation truth table)
                // plus the LIVE registration — PING answers the
                // bridge version through the VM, and
                // SAVE_CONFIG's refusal classes answer 0 here
                // without writing anything: an unknown setting
                // as a two-argument call and with force set, a
                // known setting with empty text unconfirmed.
                // Every one of those calls returns before the
                // target probes, by construction. The write
                // path itself — and the -3 path, which needs a
                // real pre-existing override to convict — is
                // deliberately NOT exercised at boot: a boot
                // write would clobber the user's real
                // dls-<model>.xml overrides. Both are
                // hardware-proof only, with the SirenEditor
                // client build.
                const bool bridgeOk =
                    BridgeSelfTest() &&
                    ScriptHook::invoke<int32_t>(LxApi::BRIDGE_PING) ==
                        LxApi::BRIDGE_VERSION &&
                    getNativeCallStatus() == NativeCall_Ok &&
                    ScriptHook::invoke<int32_t>(
                        LxApi::BRIDGE_SAVE_CONFIG, 3, "x") == 0 &&
                    getNativeCallStatus() == NativeCall_Ok &&
                    ScriptHook::invoke<int32_t>(
                        LxApi::BRIDGE_SAVE_CONFIG, 3, "x", 1) == 0 &&
                    getNativeCallStatus() == NativeCall_Ok &&
                    ScriptHook::invoke<int32_t>(
                        LxApi::BRIDGE_SAVE_CONFIG, 13, "", 0) == 0 &&
                    getNativeCallStatus() == NativeCall_Ok;
                Check2(bridgeOk);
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
                // G-D3 (2026-11-14): the offence picker's
                // licence-state coverage — the court's Revoked
                // state (5) is detectable by exactly its own
                // row and files under the pack's DWLS/R
                // citation; the shipped rows' states are
                // unchanged (the pure table pin in ped_menus).
                Check2(StopOffencesSelfTest());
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
                // X-14 residue (2026-11-14), pinned on the
                // same traits: CalloutOpenCarryHitClause is
                // the pure half of the Open Carry verb's
                // failed branch — trait values and the
                // subject's own wanted flag in, clause
                // decision out: the records-hit clause fires
                // only for an unlicensed carrier who is
                // himself wanted; an unlicensed carrier who
                // is not wanted fails on the permit alone; a
                // licensed carrier and a non-carrier never
                // carry the clause whatever the wanted flag
                // says. The (carries, unlicensed, wanted)
                // cell is the clause's only home.
                const char* fxDict = nullptr;
                const char* fxClip = nullptr;
                int32_t fxFlags = 0;
                // K-1 Cite-pick repair + end-reason log
                // (resolution audit, 2026-11-15), pinned on
                // the shipped tables: the dead needles find
                // nothing, the repaired needles land on the
                // entries the handler's comment names, the
                // poaching charge find lands on "(M)Poaching",
                // and every one of the 42 end reasons has a
                // wire name (the two reserved choreo names
                // included; the 42nd is PF-4's chase-dead,
                // appended 2026-11-16).
                const int32_t citePeace =
                    CalloutFindCitation("Disturbing", "Peace");
                const int32_t citeEquip = CalloutFindCitation(
                    "Improper Lighting", "No Light at Night");
                const int32_t citeReckless =
                    CalloutFindCitation("Reckless", "Careless");
                const int32_t chargePoach =
                    CalloutFindCharge("Poaching");
                const int32_t citeGraffiti = CalloutFindCitation(
                    "Graffiti", "594.8");
                bool reasonNamesOk = kCoEndReasonCount == 43;
                for (int32_t r = 0; r < kCoEndReasonCount; ++r)
                    if (!CalloutEndReasonName(r)[0] ||
                        CoAnimStrEq(CalloutEndReasonName(r),
                                    "unknown"))
                        reasonNamesOk = false;
                Check2(PersonaSeedCarries(5) &&
                       !PersonaSeedCarries(6) &&
                       !PersonaSeedCarries(0) &&
                       PersonaSeedFirearmLicensed(5) &&
                       PersonaSeedCarries(77) &&
                       !PersonaSeedFirearmLicensed(77) &&
                       !PersonaSeedFirearmLicensed(6) &&
                       CalloutOpenCarryHitClause(true, false,
                                                 true) &&
                       !CalloutOpenCarryHitClause(true, false,
                                                  false) &&
                       !CalloutOpenCarryHitClause(true, true,
                                                  true) &&
                       !CalloutOpenCarryHitClause(true, true,
                                                  false) &&
                       !CalloutOpenCarryHitClause(false, false,
                                                  true) &&
                       !CalloutOpenCarryHitClause(false, false,
                                                  false) &&
                       !CalloutOpenCarryHitClause(false, true,
                                                  true) &&
                       !CalloutOpenCarryHitClause(false, true,
                                                  false) &&
                       // K-1 + §7 pins (see the locals above):
                       // the shipped dead needles find nothing
                       // in either table; the repaired picks
                       // land on their named entries.
                       CalloutFindCitation("Disturbance",
                                           "Disorderly") < 0 &&
                       CalloutFindCitation("Hunting",
                                           "Poach") < 0 &&
                       CalloutFindCitation("Defective",
                                           "Equipment") < 0 &&
                       citePeace >= 0 &&
                       CalloutNameHas(
                           kClCitations[citePeace].name,
                           "Disturbing the Peace") &&
                       citeEquip >= 0 &&
                       CalloutNameHas(
                           kClCitations[citeEquip].name,
                           "Improper Lighting") &&
                       citeReckless >= 0 &&
                       CalloutNameHas(
                           kClCitations[citeReckless].name,
                           "Driving") &&
                       chargePoach >= 0 &&
                       CalloutNameHas(
                           kClCharges[chargePoach].name,
                           "Poaching") &&
                       citeGraffiti >= 0 &&
                       CalloutNameHas(
                           kClCitations[citeGraffiti].name,
                           "Graffiti") &&
                       reasonNamesOk &&
                       CoAnimStrEq(
                           CalloutEndReasonName(kCoEndLeave),
                           "leave") &&
                       CoAnimStrEq(
                           CalloutEndReasonName(kCoEndCiteFiled),
                           "cite-filed") &&
                       CoAnimStrEq(
                           CalloutEndReasonName(
                               kCoEndChoreoTimeoutEnd),
                           "choreo-timeout-end") &&
                       CoAnimStrEq(
                           CalloutEndReasonName(
                               kCoEndChoreoAbortEnd),
                           "choreo-abort-end") &&
                       CoAnimStrEq(
                           CalloutEndReasonName(kCoEndBuildFail),
                           "build-fail") &&
                       CoAnimStrEq(CalloutEndReasonName(-1),
                                   "unknown") &&
                       // F-3: the Traffic Stop Backup
                       // situation table's boundaries
                       // (warrant 40 / flee 20 / comply 40).
                       CalloutTsbSituationFor(0) ==
                           kCoTsbWarrant &&
                       CalloutTsbSituationFor(39) ==
                           kCoTsbWarrant &&
                       CalloutTsbSituationFor(40) ==
                           kCoTsbFlee &&
                       CalloutTsbSituationFor(59) ==
                           kCoTsbFlee &&
                       CalloutTsbSituationFor(60) ==
                           kCoTsbComply &&
                       CalloutTsbSituationFor(99) ==
                           kCoTsbComply &&
                       // A/B box + shared lifetime
                       // (2026-11-14): the rect function
                       // reproduces both of his photo cases
                       // from the composed lines alone —
                       // the one-line-RP card (Suspicious
                       // Parked Car: left 0.066, width
                       // 0.149, top 0.737 lifted) and the
                       // two-line-RP card (K9 Backup
                       // Required: width 0.1455, top 0.737
                       // lifted) — and the duration seams
                       // carry the game's own formulas
                       // (MESSAGETEXT 13000 + 25/char,
                       // TICKER 10000 + 25/char), with the
                       // TU multiplier realising the one
                       // shared lifetime on a real body
                       // length (the K9 offer's 164 chars:
                       // natural 17100 ms -> 17500 ms).
                       // Lift (2026-11-15): both cases'
                       // tops are 0.737 after the minimap
                       // lift (bottom 0.768, clear of the
                       // highest measured minimap top
                       // 0.771) — the clearance is pinned
                       // directly below, not just implied
                       // by the top range.
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .x > 0.0645f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .x < 0.0675f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .w > 0.1475f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .w < 0.1505f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .top > 0.7355f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .top < 0.7385f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: Suspicious Parked Car",
                           "Skid Row - Code 2",
                           "RP: member of the public")
                               .top + kOfferBoxHeight <
                           0.771f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: K9 Backup Required",
                           "Skid Row - Code 3",
                           "RP: unit requests K9 for a "
                           "vehicle search")
                               .w > 0.1440f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: K9 Backup Required",
                           "Skid Row - Code 3",
                           "RP: unit requests K9 for a "
                           "vehicle search")
                               .w < 0.1470f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: K9 Backup Required",
                           "Skid Row - Code 3",
                           "RP: unit requests K9 for a "
                           "vehicle search")
                               .top > 0.7355f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: K9 Backup Required",
                           "Skid Row - Code 3",
                           "RP: unit requests K9 for a "
                           "vehicle search")
                               .top < 0.7385f &&
                       CalloutOfferBoxRect(
                           "LOS SANTOS POLICE DEPT.",
                           "Call: K9 Backup Required",
                           "Skid Row - Code 3",
                           "RP: unit requests K9 for a "
                           "vehicle search")
                               .top + kOfferBoxHeight <
                           0.771f &&
                       CalloutFeedMessageTextMs(150) == 16750 &&
                       CalloutFeedTickerMs(159) == 13975 &&
                       CalloutOfferTimeMultiplier(164) *
                               17100.0f >
                           17499.0f &&
                       CalloutOfferTimeMultiplier(164) *
                               17100.0f <
                           17501.0f &&
                       // A2 behaviour fix 1 (2026-11-14):
                       // the armed single's rings + arrest
                       // gate, pure halves — the flee
                       // situation fires only inside 15 m on
                       // foot; combat only inside 8.5 m;
                       // surrender only inside 10 m; a
                       // vehicle approach fires nothing at
                       // any distance; an unrolled scene
                       // never fires. The gate stands at
                       // stage 0 for every rolled situation
                       // and lifts on each of the three
                       // resolutions (stages 1/2/3); it
                       // never stands for an unrolled scene.
                       CalloutA2RingAction(kA2SitFlee, 14.9f,
                                           true) ==
                           kA2RingFlee &&
                       CalloutA2RingAction(kA2SitFlee, 15.0f,
                                           true) ==
                           kA2RingNone &&
                       CalloutA2RingAction(kA2SitFlee, 5.0f,
                                           false) ==
                           kA2RingNone &&
                       CalloutA2RingAction(kA2SitCombat, 8.4f,
                                           true) ==
                           kA2RingCombat &&
                       CalloutA2RingAction(kA2SitCombat, 8.5f,
                                           true) ==
                           kA2RingNone &&
                       CalloutA2RingAction(kA2SitCombat, 5.0f,
                                           false) ==
                           kA2RingNone &&
                       CalloutA2RingAction(kA2SitSurrender,
                                           9.9f, true) ==
                           kA2RingSurrender &&
                       CalloutA2RingAction(kA2SitSurrender,
                                           10.0f, true) ==
                           kA2RingNone &&
                       CalloutA2RingAction(kA2SitSurrender,
                                           5.0f, false) ==
                           kA2RingNone &&
                       CalloutA2RingAction(kA2SitNone, 1.0f,
                                           true) ==
                           kA2RingNone &&
                       CalloutA2ArrestGated(kA2SitSurrender,
                                            0) &&
                       CalloutA2ArrestGated(kA2SitFlee, 0) &&
                       CalloutA2ArrestGated(kA2SitCombat, 0) &&
                       !CalloutA2ArrestGated(kA2SitSurrender,
                                             1) &&
                       !CalloutA2ArrestGated(kA2SitFlee, 2) &&
                       !CalloutA2ArrestGated(kA2SitCombat, 3) &&
                       !CalloutA2ArrestGated(kA2SitNone, 0) &&
                       // A2 behaviour fix 3 (2026-11-14):
                       // the pair situations keep the shipped
                       // weights at plan time — Fight (v3/v4)
                       // 60 break-up / 40 brawl; Shots Fired
                       // (v2) 40 shootout / 30 flee / 30
                       // freeze; any other variant rolls no
                       // pair situation. The brawling pair's
                       // second act: 60 break up / 20 scatter
                       // / 20 turn.
                       CalloutA2PairSituationFor(3, 59) ==
                           kA2PairSitBreakup &&
                       CalloutA2PairSituationFor(3, 60) ==
                           kA2PairSitBrawl &&
                       CalloutA2PairSituationFor(4, 0) ==
                           kA2PairSitBreakup &&
                       CalloutA2PairSituationFor(4, 99) ==
                           kA2PairSitBrawl &&
                       CalloutA2PairSituationFor(2, 39) ==
                           kA2PairSitShootout &&
                       CalloutA2PairSituationFor(2, 40) ==
                           kA2PairSitFlee &&
                       CalloutA2PairSituationFor(2, 69) ==
                           kA2PairSitFlee &&
                       CalloutA2PairSituationFor(2, 70) ==
                           kA2PairSitFreeze &&
                       CalloutA2PairSituationFor(0, 50) ==
                           kA2PairSitNone &&
                       CalloutA2PairSituationFor(7, 50) ==
                           kA2PairSitNone &&
                       CalloutA2PairSecondAct(59) ==
                           kA2PairActBreakup &&
                       CalloutA2PairSecondAct(60) ==
                           kA2PairActScatter &&
                       CalloutA2PairSecondAct(79) ==
                           kA2PairActScatter &&
                       CalloutA2PairSecondAct(80) ==
                           kA2PairActTurn &&
                       CalloutA2PairSecondAct(99) ==
                           kA2PairActTurn &&
                       // A6 behaviour fix 4 (2026-11-14):
                       // the Warrant For Arrest roll is
                       // StarkillerVv's flee-heavy table
                       // (D7: 55 run / 25 give up / 20
                       // fight), boundaries pinned; the
                       // warrant gate stands only for the
                       // flee / combat draws and only while
                       // the borrowed engage is unresolved
                       // (stages 0/1) — the surrender draw
                       // is never gated, and Check ID's
                       // stages (2 comply / 3 fled) open
                       // the gate whatever the roll was.
                       CalloutA6WarrantSituationFor(0) ==
                           kA2SitFlee &&
                       CalloutA6WarrantSituationFor(54) ==
                           kA2SitFlee &&
                       CalloutA6WarrantSituationFor(55) ==
                           kA2SitSurrender &&
                       CalloutA6WarrantSituationFor(79) ==
                           kA2SitSurrender &&
                       CalloutA6WarrantSituationFor(80) ==
                           kA2SitCombat &&
                       CalloutA6WarrantSituationFor(99) ==
                           kA2SitCombat &&
                       CalloutA6WarrantGated(kA2SitFlee, 0) &&
                       CalloutA6WarrantGated(kA2SitFlee, 1) &&
                       CalloutA6WarrantGated(kA2SitCombat, 0) &&
                       CalloutA6WarrantGated(kA2SitCombat, 1) &&
                       !CalloutA6WarrantGated(kA2SitFlee, 2) &&
                       !CalloutA6WarrantGated(kA2SitCombat, 3) &&
                       !CalloutA6WarrantGated(kA2SitSurrender,
                                              0) &&
                       !CalloutA6WarrantGated(kA2SitSurrender,
                                              1) &&
                       !CalloutA6WarrantGated(kA2SitNone, 0) &&
                       !CalloutA6WarrantGated(kA2SitNone, 1) &&
                       // Behaviour fix 5 (2026-11-14): the
                       // presentation anim table — every
                       // kind resolves to its cited dict /
                       // clip pair and its flags; the argue
                       // and work kinds pick their clip by
                       // iparam; non-presentation kinds
                       // resolve to nothing (the executor
                       // plans no anim for them).
                       CalloutFxAnimFor(kCoFxArgueAnim, 0,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(
                           fxDict,
                           "oddjobs@assassinate@hotel@") &&
                       CoAnimStrEq(fxClip, "idle_a") &&
                       fxFlags == 1 &&
                       CalloutFxAnimFor(kCoFxArgueAnim, 1,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(fxClip, "argue_b") &&
                       CalloutFxAnimFor(kCoFxDrunkAnim, 0,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(fxDict,
                                   "random@drunk_driver_1") &&
                       CoAnimStrEq(fxClip, "drunk_idle") &&
                       fxFlags == 1 &&
                       CalloutFxAnimFor(kCoFxSleepAnim, 0,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(
                           fxDict,
                           "amb@world_human_sunbathe@female@back@base") &&
                       CoAnimStrEq(fxClip, "base") &&
                       fxFlags == 1 &&
                       CalloutFxAnimFor(kCoFxWoundedAnim, 0,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(fxDict, "missfra2") &&
                       CoAnimStrEq(fxClip, "lamar_base_idle") &&
                       fxFlags == (1 | 262144) &&
                       CalloutFxAnimFor(kCoFxWorkAnim, 0,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(
                           fxDict,
                           "amb@world_human_clipboard@male@idle_a") &&
                       CoAnimStrEq(fxClip, "idle_a") &&
                       fxFlags == 1 &&
                       CalloutFxAnimFor(kCoFxWorkAnim, 1,
                                        fxDict, fxClip,
                                        fxFlags) &&
                       CoAnimStrEq(fxDict,
                                   "missheist_agency2aig_1") &&
                       CoAnimStrEq(fxClip, "direct_traffic_c") &&
                       !CalloutFxAnimFor(kCoFxWanderPed, 0,
                                         fxDict, fxClip,
                                         fxFlags) &&
                       !CalloutFxAnimFor(kCoFxVandalAnim, 0,
                                         fxDict, fxClip,
                                         fxFlags) &&
                       // Behaviour fix 6 (2026-11-14): the
                       // spawn-placement classes (D2) — the
                       // classifier mirrors the planner's
                       // own branches: pure on-foot scenes
                       // resolve to the road edge, mixed
                       // scenes split (peds to the edge,
                       // vehicles stay on the node), vehicle
                       // scenes / stop tableaux / sheet
                       // scenes keep the node; the
                       // acceptance window keeps a resolved
                       // point out of the lane (>= 2 m from
                       // the node) and at the scene (<= 14 m,
                       // within 4 m of the node's height),
                       // boundaries pinned.
                       CalloutSpotEdgeClass(kCoArchA1, 0, 1,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA1, 0, 2,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA1, 1, 12,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA1, 1, 3,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA1, 1, 14,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA1, 1, 15,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA1, 2, 17,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA1, 3, 0,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA1, 4, 4,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA1, 5, 19,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA1, 6, 20,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA1, 7, 88,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA2, 0, 24,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA2, 1, 27,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA2, 5, 29,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA2, 7, 82,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA2, 8, 91,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA2, 90, 92,
                                            0) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA6, 0, 49,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA6, 0, 50,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA6, 1, 51,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA6, 1, 61,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA6, 1, 62,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA6, 2, 52,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA6, 3, 53,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA6, 4, 55,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA6, 6, 57,
                                            -1) ==
                           kCoSpotMixed &&
                       CalloutSpotEdgeClass(kCoArchA6, 7, 58,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA6, 8, 59,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA6, 17, 78,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA6, 22, 87,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA6, 90, 93,
                                            1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA7, 1, 64,
                                            -1) ==
                           kCoSpotFoot &&
                       CalloutSpotEdgeClass(kCoArchA7, 0, 63,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA3, 3, 90,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA4, 0, 34,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA5, 0, 43,
                                            -1) ==
                           kCoSpotKeep &&
                       CalloutSpotEdgeClass(kCoArchA8, 0, 67,
                                            -1) ==
                           kCoSpotKeep &&
                       !CalloutEdgeAccept(0.0f, 0.0f, 0.0f) &&
                       !CalloutEdgeAccept(1.9f, 0.0f, 0.0f) &&
                       CalloutEdgeAccept(2.0f, 0.0f, 0.0f) &&
                       CalloutEdgeAccept(0.0f, 14.0f, 0.0f) &&
                       !CalloutEdgeAccept(0.0f, 14.1f, 0.0f) &&
                       CalloutEdgeAccept(5.0f, 0.0f, 4.0f) &&
                       !CalloutEdgeAccept(5.0f, 0.0f, 4.1f) &&
                       !CalloutEdgeAccept(5.0f, 0.0f, -4.1f) &&
                       // Behaviour fix 7 (2026-11-14, D3 +
                       // D4): the cruising classification and
                       // speeds, pure — the chase family (A6
                       // v9–16, A4 v9–11) cruises at 18, the
                       // parked pair (A4 v4/v8) at 10, A6
                       // v17 is NOT reclassed (it already
                       // rolls via stage 21), and nothing
                       // outside the set cruises. The flee
                       // mark's band: stages 21/22 always, a
                       // stage-0 scene only while its cruise
                       // stands, never stage 20 (the pursuit
                       // owns the mark there).
                       CalloutCruisesAtSpawn(kCoArchA6, 9) &&
                       CalloutCruisesAtSpawn(kCoArchA6, 12) &&
                       CalloutCruisesAtSpawn(kCoArchA6, 16) &&
                       !CalloutCruisesAtSpawn(kCoArchA6, 17) &&
                       !CalloutCruisesAtSpawn(kCoArchA6, 0) &&
                       !CalloutCruisesAtSpawn(kCoArchA6, 22) &&
                       CalloutCruisesAtSpawn(kCoArchA4, 9) &&
                       CalloutCruisesAtSpawn(kCoArchA4, 10) &&
                       CalloutCruisesAtSpawn(kCoArchA4, 11) &&
                       CalloutCruisesAtSpawn(kCoArchA4, 4) &&
                       CalloutCruisesAtSpawn(kCoArchA4, 8) &&
                       !CalloutCruisesAtSpawn(kCoArchA4, 0) &&
                       !CalloutCruisesAtSpawn(kCoArchA4, 3) &&
                       !CalloutCruisesAtSpawn(kCoArchA4, 5) &&
                       !CalloutCruisesAtSpawn(kCoArchA1, 0) &&
                       !CalloutCruisesAtSpawn(kCoArchA2, 0) &&
                       !CalloutCruisesAtSpawn(kCoArchA7, 0) &&
                       CalloutCruiseIsPair(kCoArchA4, 4) &&
                       CalloutCruiseIsPair(kCoArchA4, 8) &&
                       !CalloutCruiseIsPair(kCoArchA4, 9) &&
                       !CalloutCruiseIsPair(kCoArchA6, 10) &&
                       CalloutCruiseSpeed(kCoArchA6, 10) ==
                           18.0f &&
                       CalloutCruiseSpeed(kCoArchA4, 9) ==
                           18.0f &&
                       CalloutCruiseSpeed(kCoArchA4, 4) ==
                           10.0f &&
                       CalloutCruiseSpeed(kCoArchA4, 8) ==
                           10.0f &&
                       CalloutCruiseSpeed(kCoArchA6, 17) ==
                           0.0f &&
                       CalloutCruiseSpeed(kCoArchA1, 0) ==
                           0.0f &&
                       CalloutFleeBlipBand(21, false) &&
                       CalloutFleeBlipBand(22, false) &&
                       CalloutFleeBlipBand(0, true) &&
                       !CalloutFleeBlipBand(0, false) &&
                       !CalloutFleeBlipBand(20, true) &&
                       !CalloutFleeBlipBand(1, true) &&
                       // Behaviour fix 8 (2026-11-14): the
                       // knife pair's two PC branches and
                       // the live-discovery gate, pure — the
                       // mid-flee turn ring is 8.5 m for the
                       // flee draw and 10 m for the attack
                       // branch's second watch, 0 for
                       // anything else; the victim branch's
                       // stage-0 flee fires only inside 15 m
                       // on foot; the discovery gate admits
                       // only the sleeper (A1 v5, desc 19)
                       // and the ATM robbery (A7 v1,
                       // desc 64); the bench table holds 13
                       // models, the ATM table 4, both
                       // bounded outside their range.
                       CalloutA2TurnRing(kA2SitFlee) == 8.5f &&
                       CalloutA2TurnRing(kA2SitCombat) == 10.0f &&
                       CalloutA2TurnRing(kA2SitSurrender) ==
                           0.0f &&
                       CalloutA2TurnRing(kA2SitNone) == 0.0f &&
                       CalloutA2VictimAction(14.9f, true) ==
                           kA2RingFlee &&
                       CalloutA2VictimAction(15.0f, true) ==
                           kA2RingNone &&
                       CalloutA2VictimAction(5.0f, false) ==
                           kA2RingNone &&
                       CalloutObjectScene(kCoArchA1, 5, 19) &&
                       CalloutObjectScene(kCoArchA7, 1, 64) &&
                       !CalloutObjectScene(kCoArchA7, 0, 63) &&
                       !CalloutObjectScene(kCoArchA1, 5, 20) &&
                       !CalloutObjectScene(kCoArchA2, 0, 24) &&
                       CalloutBenchModelCount() == 13 &&
                       CalloutBenchModel(0) == 0x6BA514ACu &&
                       CalloutBenchModel(12) == 0x4CECE57Bu &&
                       CalloutBenchModel(13) == 0 &&
                       CalloutAtmModelCount() == 4 &&
                       CalloutAtmModel(0) == 0xCC179926u &&
                       CalloutAtmModel(3) == 0x1E34B5C2u &&
                       CalloutAtmModel(4) == 0);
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
                       !FriskFirearmFind(1, 1, true) &&
                       // DECISION 4 (2026-11-14): the
                       // frisk yield shape's pure halves —
                       // the tier bands at both weight sets
                       // (clean Red <15, Yellow <45;
                       // carrier Red <40, Yellow <75), the
                       // haul size (2 + a 0..3 draw), and
                       // the draw ranges being the shipped
                       // table's own sev partition.
                       FriskTierForDraw(0, false) == 0 &&
                       FriskTierForDraw(14, false) == 0 &&
                       FriskTierForDraw(15, false) == 1 &&
                       FriskTierForDraw(44, false) == 1 &&
                       FriskTierForDraw(45, false) == 2 &&
                       FriskTierForDraw(99, false) == 2 &&
                       FriskTierForDraw(0, true) == 0 &&
                       FriskTierForDraw(39, true) == 0 &&
                       FriskTierForDraw(40, true) == 1 &&
                       FriskTierForDraw(74, true) == 1 &&
                       FriskTierForDraw(75, true) == 2 &&
                       FriskTierForDraw(99, true) == 2 &&
                       FriskHaulCount(0) == 2 &&
                       FriskHaulCount(1) == 3 &&
                       FriskHaulCount(2) == 4 &&
                       FriskHaulCount(3) == 5 &&
                       FriskTablePartitionOk() &&
                       // X-13 (2026-11-14): the occupant
                       // presentation gate — a latched
                       // occupant shows exactly when his
                       // join still validates as his (Gate
                       // D), and no occupant rows exist
                       // outside a live stop (the boot
                       // battery's own state: the menu
                       // pins' == 7 counts above read the
                       // same closed gate).
                       StopOccupantRevealable(true, true, true,
                                              7, 7) &&
                       !StopOccupantRevealable(false, true,
                                               true, 7, 7) &&
                       !StopOccupantRevealable(true, false,
                                               true, 7, 7) &&
                       !StopOccupantRevealable(true, true,
                                               false, 7, 7) &&
                       !StopOccupantRevealable(true, true,
                                               true, 8, 7) &&
                       StopOccupantRowCount() == 0);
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
                // an arrest. Folded into the same call: the
                // mimic catch-up threshold (EXTFIX-B6) — due
                // strictly past PC's 45 m, never at or inside
                // it.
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
                                    3500) == kExitGateStop &&
                       MimicCatchupDue(45.1f) &&
                       !MimicCatchupDue(45.0f) &&
                       !MimicCatchupDue(12.0f));
                // Batch 2 (BF2, B-16): the seated driver's
                // looping idle — the pure pair: sober leans
                // toward the window (the taxi driver's own
                // clip), drunk idles in his seat (the drunk
                // driver's own clip), both AF_LOOPING.
                const char* sbDict = nullptr;
                const char* sbClip = nullptr;
                int32_t sbFlags = 0;
                const char* dkDict = nullptr;
                const char* dkClip = nullptr;
                int32_t dkFlags = 0;
                Check2(StopSeatedAnimFor(false, sbDict, sbClip,
                                         sbFlags) &&
                       CoAnimStrEq(sbDict, "oddjobs@taxi@driver") &&
                       CoAnimStrEq(sbClip, "leanover_idle") &&
                       sbFlags == 1 &&
                       StopSeatedAnimFor(true, dkDict, dkClip,
                                         dkFlags) &&
                       CoAnimStrEq(dkDict, "random@drunk_driver_2") &&
                       CoAnimStrEq(dkClip, "driver_idle_m") &&
                       dkFlags == 1);
                // Batch 2 (BF2, B-15): the walk-back gate —
                // pure: a held car, a man out of it and on
                // foot, nobody owning him or aiming at him,
                // within 25 m. Every failing term refuses.
                Check2(StopWalkBackApplies(true, true, false, false,
                                           25.0f) &&
                       StopWalkBackApplies(true, true, false, false,
                                           0.0f) &&
                       !StopWalkBackApplies(true, true, false, false,
                                            25.01f) &&
                       !StopWalkBackApplies(false, true, false,
                                            false, 1.0f) &&
                       !StopWalkBackApplies(true, false, false,
                                            false, 1.0f) &&
                       !StopWalkBackApplies(true, true, true,
                                            false, 1.0f) &&
                       !StopWalkBackApplies(true, true, false,
                                            true, 1.0f));
                // Batch 2 (BF2, B-15): the re-seat's
                // free-seat pick — pure, driver-first: his
                // own seat when free, the passenger seats in
                // order when it is not, -2 when every seat is
                // taken.
                Check2(StopWalkBackSeatFor(true, true, true,
                                           true) == -1 &&
                       StopWalkBackSeatFor(false, true, true,
                                           true) == 0 &&
                       StopWalkBackSeatFor(false, false, true,
                                           true) == 1 &&
                       StopWalkBackSeatFor(false, false, false,
                                           true) == 2 &&
                       StopWalkBackSeatFor(false, false, false,
                                           false) == -2);
                // FIX11 (S4-9): the walk-back arm's end
                // predicate — pure: the release ends arm it
                // for an ordered-out driver; fled / towed /
                // lost never do, and a seated driver never
                // walks back.
                Check2(StopWalkBackArmEnd(kStopLetGo, true) &&
                       StopWalkBackArmEnd(kStopSirenOff, true) &&
                       StopWalkBackArmEnd(kStopAbandoned, true) &&
                       StopWalkBackArmEnd(kStopDuty, true) &&
                       !StopWalkBackArmEnd(kStopFled, true) &&
                       !StopWalkBackArmEnd(kStopTowed, true) &&
                       !StopWalkBackArmEnd(kStopLost, true) &&
                       !StopWalkBackArmEnd(kStopLetGo, false));
                // FIX11 (S4-9): Follow speed — the officer's
                // speed clamped 6.5..17, and 17 whenever the
                // gap exceeds 21 m.
                Check2(StopFollowSpeedFor(10.0f, 5.0f) == 10.0f &&
                       StopFollowSpeedFor(3.0f, 5.0f) == 6.5f &&
                       StopFollowSpeedFor(20.0f, 5.0f) == 17.0f &&
                       StopFollowSpeedFor(6.0f, 22.0f) == 17.0f &&
                       StopFollowSpeedFor(6.5f, 21.0f) == 6.5f);
                // FIX11 (S4-9): MimicMe's chase distance —
                // length x 3.95, clamped 20..34 m (the middle
                // value is a range pin: 6.0 x 3.95 is 23.7 in
                // exact arithmetic, and float rounding must
                // not be pinned to a literal).
                Check2(StopMimicTargetDist(4.6f) == 20.0f &&
                       StopMimicTargetDist(6.0f) > 23.0f &&
                       StopMimicTargetDist(6.0f) < 24.0f &&
                       StopMimicTargetDist(10.0f) == 34.0f);
                // FIX11 (S4-9): MimicMe's speed — officer + 4,
                // clamped 10..20 m/s.
                Check2(StopMimicSpeedFor(8.0f) == 12.0f &&
                       StopMimicSpeedFor(2.0f) == 10.0f &&
                       StopMimicSpeedFor(20.0f) == 20.0f);
                // FIX11 (S4-9): the marker's done rule — PC's
                // "< 1.5 m", strictly less.
                Check2(StopMarkerDone(1.4f) &&
                       !StopMarkerDone(1.5f) &&
                       !StopMarkerDone(3.0f));
                // FIX11 (S4-9): the follow/mimic engage gate —
                // the car must exist, the driver seated, and
                // it stopped (<= 0.2 m/s). Every failing term
                // refuses.
                Check2(StopFollowSafetyOk(true, true, 0.0f) &&
                       StopFollowSafetyOk(true, true, 0.2f) &&
                       !StopFollowSafetyOk(true, true, 0.21f) &&
                       !StopFollowSafetyOk(false, true, 0.0f) &&
                       !StopFollowSafetyOk(true, false, 0.0f));
                // FIX11 (S4-9): LockPlayerDoors' desired state
                // — in the car, > 4 locks and < 0.2 unlocks;
                // on foot, > 5.2 locks and < 3.5 unlocks;
                // between the bounds the held state stands.
                Check2(StopLockDesired(true, 5.0f, 0.0f, 0) == 2 &&
                       StopLockDesired(true, 0.1f, 0.0f, 2) == 1 &&
                       StopLockDesired(true, 2.0f, 0.0f, 2) == 2 &&
                       StopLockDesired(true, 2.0f, 0.0f, 1) == 1 &&
                       StopLockDesired(false, 0.0f, 6.0f, 0) == 2 &&
                       StopLockDesired(false, 0.0f, 3.0f, 2) == 1 &&
                       StopLockDesired(false, 0.0f, 4.0f, 2) == 2 &&
                       StopLockDesired(false, 0.0f, 4.0f, 1) == 1);
                // FIX11 (S4-9): the marker's D-pad step — 1 m
                // in the officer's frame (facing north here):
                // Up forward, Down back, Left west, Right east.
                {
                    float ox = 0.0f, oy = 0.0f;
                    Check2(StopPlaceStepOffset(0, 0.0f, 1.0f, ox,
                                               oy) &&
                           ox == 0.0f && oy == 1.0f &&
                           StopPlaceStepOffset(1, 0.0f, 1.0f, ox,
                                               oy) &&
                           ox == 0.0f && oy == -1.0f &&
                           StopPlaceStepOffset(2, 0.0f, 1.0f, ox,
                                               oy) &&
                           ox == -1.0f && oy == 0.0f &&
                           StopPlaceStepOffset(3, 0.0f, 1.0f, ox,
                                               oy) &&
                           ox == 1.0f && oy == 0.0f &&
                           !StopPlaceStepOffset(4, 0.0f, 1.0f, ox,
                                                oy));
                }
                // Batch 2 (BF2, B-24): the shoot-foot
                // sequence's stage-0 decision — pure: out
                // with a weapon to shoot at fires; out with
                // nobody to shoot at flees; seated on the
                // first window retries the exit alone; seated
                // on the second flees.
                Check2(StopShootFootStage0(true, true, false) ==
                           kShootFootDecideFire &&
                       StopShootFootStage0(true, true, true) ==
                           kShootFootDecideFire &&
                       StopShootFootStage0(true, false, false) ==
                           kShootFootDecideFlee &&
                       StopShootFootStage0(false, true, false) ==
                           kShootFootDecideRetry &&
                       StopShootFootStage0(false, true, true) ==
                           kShootFootDecideFlee &&
                       StopShootFootStage0(false, false, true) ==
                           kShootFootDecideFlee);
                // Report: capture the boot results for the file
                // writer (the writer adds the DLS memory backend's
                // live rows; Run() rewrites the file when they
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
                g_testReport.bridgeOk = bridgeOk;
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
    r.Add(" persons=360 cases=432");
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
    r.Add("\nBRIDGE sireneditor v1 ");
    r.Add(t.bridgeOk ? "OK" : "FAIL");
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
