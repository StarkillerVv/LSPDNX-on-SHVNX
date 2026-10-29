#pragma once
// DLS public declarations (extracted from core.h, LSPDNX
// Phase 2 step 7): config/mode types, stage + sequence
// constants, the runtime instance + siren plan types, the
// pick-store + scan/stage log externs, and the Dls* public
// prototypes. The memory-backend state and layout constants
// are NOT here - they live in the private dls_mem.h. The
// DlsPickStore struct (in-class bodies) is position-pinned
// and stays in core.h. Definitions: dls.cpp + core.cpp.

struct DlsPickStore;

constexpr int32_t kDlsMaxSeqItems = 24;
constexpr int32_t kDlsMaxLights = 20;
constexpr int32_t kDlsStepMs = 30; // 32 steps x 30 ms = 960 ms loop
constexpr int32_t kDlsFleetTestRow = 3;

struct DlsFleetModel {
    const char* name;
    uint32_t rgb[kDlsMaxLights];
    bool templatePolice; // use the DLS template's exact stage items
};

constexpr int8_t kDlsSiren = 0, kDlsHeadL = 1, kDlsHeadR = 2, kDlsTailL = 3,
                 kDlsTailR = 4, kDlsIndL = 5, kDlsIndR = 6;

struct DlsSeqItem {
    int8_t kind = kDlsSiren;
    int8_t id = 0;    // 1-based siren id when kind == kDlsSiren
    uint32_t seq = 0; // bit k = on/off at step k
    int16_t phase = -1; // the Item's phase="..." value in hundredths
                        // of a radian (0..628) — the Livelights v21+
                        // contract, mirrored from the editor's model;
                        // -1 = absent (the record's stock +0x14 word
                        // stands at compose). Applied to siren items
                        // only: +0x14 is a per-light record word.
};

struct DlsMode {
    bool present = false;
    bool applyDefaultSiren = false; // apply_default_siren_settings="true"
    // Per-stage extension attributes (LIVELIGHTS-STAGE-PREP §§2/4/5 —
    // the Livelights editor's export contract):
    int8_t siren = 0;  // siren="off" -> 1 (Off); absent / "auto" -> 0
                       // (Auto). RUNTIME since 2026-10-25 (his direct
                       // order, releasing the §2 hold): an Off stage
                       // NEVER disengages the siren — the system stays
                       // engaged so the stage lighting burns; the stage
                       // latches the audio muted and sets has_siren_on
                       // off via SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON
                       // (DlsSirenTick; semantics corrected the same
                       // day after the first build's disengage killed
                       // the Stage 0/1 lights on hardware). Auto stages
                       // are governed SOLELY by the manual muted-siren
                       // toggle.
    int8_t tails = 0;  // tails=: 0 = Auto (absent; stock word stands),
                       // 1 = Off (tail sequencer words written 0),
                       // 2 = On (written all-ones). Tri-state
                       // vocabulary per HEADTAIL-TRISTATE.md; heads=
                       // is reserved, NOT parsed.
    int32_t bpm = 0;   // bpm="3520": the setting header clock written
                       // on stage entry; 0 = none (stock BPM restored).
    // The Livelights v22 contract (the editor's export spellings,
    // mirrored field-for-field from its data model): the stage's
    // steady set + master (steady="3,6" / steadyon="1"), the steady
    // recipe float (steadyf=, default 2.0), the brightness
    // (brightness="135" hundredths, the editor's 25..200 range;
    // -1 = none) and the per-stage BPM boost (boost="3520").
    // Absence = each field's default, like siren= above. All of
    // them are live at compose (DlsMemApplyMode); siren= drives
    // the DlsSirenTick runtime (2026-10-25).
    uint32_t steadySet = 0;   // bit i = light i+1 is a steady member
    bool steadyOn = false;    // the steady master
    bool steadyNamed = false; // any steady attribute was present
    float steadyF18 = 2.0f;   // the +0x18 recipe float for members
    int32_t brightness = -1;  // RGB colour multiplier, hundredths
    bool boost = false;       // boost="3520": header BPM 3520 wins
                              // over bpm= while the stage applies
    // The Livelights v23 contract: the stage's buffer pin
    // (pin="on" / pin="off") and its pin-times mode
    // (pintimes="fresh" / pintimes="clock"). Absent pin= ->
    // Off; absent pintimes= -> Clock; malformed -> absent.
    bool pin = false;         // the stage's buffer-pin slot
    bool pinClock = true;     // true = Clock, false = Fresh
    bool pinNamed = false;    // any pin attribute was present
    DlsSeqItem items[kDlsMaxSeqItems];
    int32_t itemCount = 0;
    void AddItem(int8_t kind, int32_t id, uint32_t seq,
                 int16_t phase = -1) {
        if (itemCount >= kDlsMaxSeqItems) return;
        items[itemCount].kind = kind;
        items[itemCount].id = int8_t(id);
        items[itemCount].seq = seq;
        items[itemCount].phase = phase;
        ++itemCount;
        present = true;
    }
};

struct DlsCfg {
    bool valid = false;
    int32_t lightCount = 0;
    uint32_t lightRgb[kDlsMaxLights] = {}; // 0xRRGGBB, carcols siren order
    DlsMode stages[4]; // slot = stage NUMBER (Stage 0..3), 1:1 (§1).
                       // Slot 3 is RESERVED (§1 final model): it
                       // always holds the canonical stock mode —
                       // producers (parser, embedded builder) emit
                       // exactly that, and no config content ever
                       // lands in it. The same holds for any slot
                       // 0-2 a config does not define (his ruling,
                       // 2026-10-24: stages 0-2 are config-defined,
                       // undefined = stock): producers canonicalize
                       // undefined slots to the same stock mode, so
                       // an undefined stage applies as the full
                       // snapshot restore, identical in kind to
                       // Stage 3.
    int32_t cycleStage[4] = {}; // the stage cycle: ALWAYS the fixed
                                // {0, 1, 2, 3}, in number order (his
                                // ruling, 2026-10-24 — every config
                                // walks 0-1-2-3). The declared Stages
                                // group no longer governs membership
                                // or walk order; it is still parsed
                                // (it gates which modes land in the
                                // slots, as before).
    int32_t cycleLen = 0;       // always 4 in a produced config
    int32_t dormantModes = 0;              // non-stage modes parsed
    bool hasAudio = false;                 // an <Audio> section was present
};

constexpr uint32_t kDlsSeqAltA = 0x55555555u; // 1010...
constexpr uint32_t kDlsSeqAllOn = 0xFFFFFFFFu; // steady (Stanier S1)
constexpr int32_t kDlsStageOff = -1;

struct DlsInstance {
    Vehicle veh = 0;
    uint32_t model = 0;
    const DlsCfg* cfg = nullptr;
    int32_t source = 0;
    int32_t sel = 0; // effective config selection (1 Embedded,
                     // 2 SD slot 1, 3..12 Extra 1..10,
                     // 13..22 Livelights 1..10)
    int32_t stage = kDlsStageDefault; // stage NUMBER
                                  // (cfg.stages[stage]), or
                                  // kDlsStageOff when no stage
                                  // applies (§1); a car starts
                                  // at the default stage (above)
    int32_t settingId = 0; // model's sirenSettings id (0 = none)
    uint8_t indState = 0xFF; // bit0 left, bit1 right; 0xFF untouched
};

struct DlsSirenPlan {
    bool setMuted = false;
    bool mutedValue = false;
    bool setActAsIf = false;
    bool actAsIfValue = false;
    bool latch = false;
};

struct DlsSlotMap {
    uint32_t model = 0;
    bool probed = false;
    uint32_t avail = 0;
    uint32_t broken = 0;
};

struct VehModelName {
    uint32_t hash;
    const char* name;
};
extern const VehModelName kVehicleNames[32];

struct DlsScanLog {
    int32_t state = 0;    // 0 running, 1 found, 2 not found
    int32_t ms = -1;      // time-to-found (game timer, ms)
    int32_t early = 0;    // 1 = the early-exit path took it (§7)
    int32_t blocks = 0;   // found blocks at finish
    int32_t anchorId = 0; // anchor setting id
    int32_t rejects = 0;  // candidates that failed inline proof
};

struct DlsStageLog {
    bool valid = false;
    int32_t stage = 0;
    int32_t items = 0;    // sequence items in the applied mode
    int32_t phases = 0;   // siren items carrying a phase=
    int32_t steady = 0;   // steady-set members
    int32_t steadyOn = 0; // the steady master
    int32_t bright = -1;  // brightness hundredths (-1 = none)
    int32_t boost = 0;    // the stage's boost slot
    int32_t bpm = 0;      // the stage's bpm= (0 = none)
    int32_t siren = 0;    // the stage's siren= (runtime, §2)
    int32_t pin = 0;      // the stage's pin= slot (v23)
};

extern DlsPickStore* g_dlsPickStore;
extern DlsScanLog g_dlsScanLog;
extern DlsStageLog g_dlsStageLog;
extern DlsInstance g_dls;

void DlsAttach(DlsInstance& in, Vehicle veh, const DlsCfg* cfg, int32_t source, uint32_t model, int32_t sel);
uint32_t DlsBitReverse32(uint32_t w);
void DlsComposeHeadTailWords(const DlsMode& mode, const uint32_t* snap, uint32_t out[4]);
void DlsComposeLightWords(const DlsMode& mode, int32_t light, const uint32_t* snap, uint32_t& flash, uint32_t& phase, uint32_t& f18, uint32_t& color);
void DlsComposeStageImage(const DlsMode& mode, const uint32_t* snap, uint32_t* img);
uint32_t DlsPhaseWordForHundredths(int32_t h);
bool DlsPinCacheHit(uint64_t cacheBlock, uint64_t cacheVeh, const DlsCfg* cacheCfg, int32_t cacheStage, int32_t cacheSetting, uint64_t veh, const DlsCfg* cfg, int32_t stage, int32_t setting);
bool DlsPinHeaderPlausible(uint64_t block, uint32_t h00, uint32_t h04);
uint32_t DlsScaleColorWord(uint32_t color, int32_t hundredths);
bool DlsSirenApplyLatch(bool nativeOn, bool latch);
uint32_t DlsSirenRtSignature(int32_t stage, bool stageOff, bool latch, bool sirenOn, bool audioOn, bool muted, bool actAsIf, bool hasSirenOn, bool toggle);
void DlsSirenStateLine(StrBuf& line, int32_t stage, bool sirenOn, bool audioOn, bool mutedEff, bool actAsIf, bool hasSirenOn, bool toggle, bool stageOff);
uint32_t DlsStageRateWord(const DlsMode& mode, uint32_t snapRate);
int32_t DlsStageStep(const DlsCfg* cfg, int32_t cur, int32_t dir);
int32_t DlsTestItemPhase(const DlsMode& mode, int32_t id);
int32_t DlsTestPhaseCount(const DlsMode& mode);
const DlsCfg* DlsResolve(uint32_t model, int32_t& sourceOut, int32_t& selOut);
int32_t DlsMenuRowCount();
void DlsMenuRow(int32_t row, const char*& label, StrBuf& value);
void DlsMenuAdjustRow(int32_t row, int32_t dir);
void DlsMenuFooter(StrBuf& out);
int32_t DlsSettingIdForModel(const char* name);
void DlsRtLogPush(const char* text);
void DlsTick();
void DlsShutdownInstance(DlsInstance& in);
bool DlsSirenEffectiveOn(Vehicle veh, bool nativeOn);
void BuildEmbeddedDls(const DlsFleetModel& fm, DlsCfg& out);
DlsSirenPlan DlsSirenStep(bool stageOff, bool latch, bool savedMuted, bool manualMuted, bool sirenOn);
bool ParseDlsText(const char* xml, size_t len, const char* model, DlsCfg& out, bool forceBind = false);
const DlsFleetModel* DlsFleetFor(const char* name);
const DlsSlotMap& DlsProbeSlots(uint32_t model, const char* name);
