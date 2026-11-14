#pragma once
// Boot self-test declarations (extracted from core.h, LSPDNX Phase 2
// step 2). TestReport is the shared report type: subsystem code
// captures its rows into g_testReport; SelfTest::Step() and the
// report writer are defined in selftest.cpp.

// ---------- boot self-test report (type shared: subsystem code
// captures its rows into g_testReport; defined in selftest.cpp) ----------
struct TestReport {
    uint32_t passed = 0, failed = 0;
    bool p1Fail = false, p2Fail = false;
    bool tablesOk = false;
    int32_t totalLoadouts = 0;
    uint32_t snapModel = 0;
    int32_t compChecked = 0, weaponCount = 0, health = 0;
    bool snapOk = false, menuOk = false;
    int32_t embLights = 0, embS2 = 0;
    bool embS3 = false, embValid = false;
    int32_t parsedItems = 0, parsedDormant = 0;
    bool parseOk = false;
    int32_t cycleSlot1 = 0;
    bool cycleHandover = false, cycleOk = false;
    int32_t finPhases = 0;  // phased items, final config stages 0+1
    int32_t finSteady = 0;  // final config stage 0 steady-set size
    bool finOk = false;
    int32_t sheriffSrc = 0;
    bool sheriffOk = false;
    int32_t garageStations = 0;
    int32_t dutyVehTotal = 0;
    bool dutyVehOk = false, snowOk = false, pointsOk = false;
    bool spawnOk = false, rosterOk = false;
    bool presetOk = false, parkedOk = false, lockerOk = false;
    bool uniformOk = false;
    int32_t presetCount = 0, lockerRows = 0;
    bool personaPullOk = false;
    // Traffic Manager: live catalog validation count + the two
    // table/format verdicts.
    int32_t tmValid = 0;
    bool tmCatOk = false, tmSceneOk = false;
    // DUI Checkpoint (PHASE5 family): template extraction
    // totals + the re-anchor / incidence / cleanup dry-runs.
    int32_t duiProps = 0, duiDropped = 0;
    bool duiTplOk = false, duiAnchorOk = false, duiIncidOk = false,
         duiCleanOk = false, duiHomeOk = false;
    // Records & Court (CompuLite): the generated penal tables'
    // counts and invariants, the records-store roundtrip, and the
    // section 19 offence mapping's completeness.
    int32_t clCharges = -1, clCitations = -1;
    int32_t clPatItems = -1, clVehItems = -1;
    bool clTablesOk = false, clRecordsOk = false, clMapOk = false;
    // Radar + ALPR (Tools): settings roundtrip, ALPR flag
    // derivation, radar zone classifier.
    bool toolsStoreOk = false, toolsAlprOk = false,
         toolsRadarOk = false;
    // Custody (PHASE8): dropoff table + nearest math, the
    // arrests pack/unpack roundtrip, transport model choice.
    bool custodyDropOk = false, custodyArrOk = false,
         custodyModelOk = false, custodyPresOk = false,
         custodyTxOk = false;
    // Callouts (PHASE9 — renumbered: Custody took PHASE8):
    // descriptor-table integrity + per-archetype counts, the
    // callouts store roundtrip, the state-machine dry run.
    int32_t coT1 = 0, coT15 = 0, coT2 = 0, coT3 = 0, coT4 = 0;
    int32_t coArch[8] = {};
    int32_t coChoreoSheets = 0, coChoreoSync = 0;
    bool coChoreoOk = false;        // the machine dry run's state
    bool coChoreoTestOk = false;    // the sheet-format test
    bool coChoreoMachineOk = false; // the machine test's verdict
    bool coTableOk = false, coStoreOk = false, coMachineOk = false;
    // Callout Manager (prep 0b): the full-roster list (shipped
    // descriptors + the locked Tier 3/4 rows) and its per-filter
    // walks.
    int32_t coMgrRows = 0, coMgrLocked = 0;
    bool coMgrOk = false;
    // Backup (PHASE10): matrix + flags + zone table integrity,
    // the registry cap/dismiss dry run + settings roundtrip,
    // region resolution + fleet-intersected picks.
    bool bkMatrixOk = false, bkRegistryOk = false, bkPickOk = false;
    bool bkPanicOk = false, bkAutoPanicOk = false;
    int32_t bkPanicWeapons = 0, bkPanicIgnored = 0;
    bool bkEmsHospOk = false, bkEmsPatientsOk = false,
         bkEmsComposeOk = false;
    int32_t bkEmsHospitals = 0;
    // Pursuit (PHASE11): latch wiring, the phase profile table,
    // the Tier 2 descriptor counts.
    bool puLatchOk = false, puPhaseOk = false, puT2Ok = false;
    bool puLevelOk = false, puDeployOk = false;
    int32_t puT2 = 0;
    // SirenEditor bridge (protocol v1): the hash literals, the
    // setting expansion table, the text verdicts, and the live
    // PING / refusal-path verdicts from the counted call site.
    bool bridgeOk = false;
    // Welcome screen (PHASE0 family): the prebuilt panel's
    // element count and the dismiss census' size, from the
    // panel builder itself.
    bool welcomeOk = false;
    int32_t welcomeElems = 0, welcomeCensus = 0;
    // Pin hardening (K-02/K-03, 2026-10-20): the DoorLock catalog
    // invariant, the headlight probe triplet, the section 20
    // service watchdog constants, and the LXP store tags.
    bool doorLockOk = false, headlightOk = false;
    // DoorLock fixes (2026-10-30): the D-1 cell quantization, the
    // fan acceptance test, the D-5 split predicate — pure seams.
    bool doorCellOk = false, doorFanOk = false, doorSplitOk = false;
    bool svcPinsOk = false, storeTagsOk = false;
    // FaceStore (LXP15) verdict — the civilian face pairing
    // is shared snapshot infrastructure and stays shipped.
    // (The EUP locker verdicts that shared this block — the
    // catalog census, the LXP14 CharStore, the skin roundtrip,
    // the Character rows — are parked with it, 2026-10-21:
    // src/parked/eup_parked.h.)
    bool faceStoreOk = false;
    int32_t doorCount = 0;
    // Stage 0-2 per-check results (one printed line each).
    bool stApiVersion = false, stSetAgency = false;
    bool stGetAgency = false, stEnsure = false;
    bool stLicense = false, stSetCites = false, stGetCites = false;
    int32_t stAgencyEvent = -1;
    int32_t stAgencyVal = -1, stEnsureSlot = -1, stLicenseVal = -1;
};
extern TestReport g_testReport;
extern bool g_testReportReady;
void WriteSelfTestFile();

// ---------- boot self-test (Step body in selftest.cpp) ----------
struct SelfTest {
    int stage = 0;
    uint32_t passed = 0, failed = 0;
    uint32_t p1Passed = 0, p1Failed = 0;
    uint32_t p2Passed = 0, p2Failed = 0;
    int32_t personaSlot = -1;
    bool personaPullOk = false;
    // Stage 0-2 per-check results, captured so the report can
    // print one line per check (section 21.6's flag: these counted
    // into passed/failed but printed nothing, so a failure here
    // was invisible in the file).
    bool stApiVersion = false, stSetAgency = false;
    bool stGetAgency = false, stEnsure = false;
    bool stLicense = false, stSetCites = false, stGetCites = false;
    int32_t stAgencyEvent = -1; // -1 = not run (on-duty branch)
    int32_t stAgencyVal = -1, stEnsureSlot = -1, stLicenseVal = -1;
    void Check(bool ok) { if (ok) ++passed; else ++failed; }
    void Check1(bool ok) { if (ok) ++p1Passed; else ++p1Failed; }
    void Check2(bool ok) { if (ok) ++p2Passed; else ++p2Failed; }
    void Step();
};
