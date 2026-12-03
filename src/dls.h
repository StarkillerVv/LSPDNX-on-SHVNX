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
    int32_t color = -1; // the Item's color="RRGGBB" (Phase 4, format
                        // spec §6.5): 0xRRGGBB when authored (exactly
                        // six hex digits), -1 = absent (the record's
                        // stock colour word is the compose base).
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
                       // toggle. (Basis corrected 2026-11-07: the
                       // ACT_AS_IF write is the LEGACY bundle's only —
                       // it never gated game AI, which yields to any
                       // engaged siren; the declared format's yield
                       // demand writes nothing either — and since
                       // the yield= leg's retirement (2026-11-13)
                       // it steers nothing: the effective-state
                       // mask that read it is deleted, and every
                       // mod consumer reads the plain state.)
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
    // (brightness="135" hundredths; Phase 4 widened the accepted
    // range to the editor's 0..1000 — 0 is an authored value,
    // distinct from absent -1) and the per-stage BPM boost
    // (boost="3520").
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
    // Phase 4 (the SirenEditor format, spec §3/§6): the split
    // siren legs, tri-state each — -1 = absent (no stage
    // opinion), 0 = Off, 1 = On. siren= above stays the legacy
    // bundle: it is the DEFAULT SOURCE for the mute leg
    // (siren="off" -> mute 1) and for the yield demand
    // (siren="off" -> yield 0) that DlsSirenDemand resolves;
    // the explicit mute= leg overrides the mute leg only.
    // yield= was the second leg until 2026-11-13: his order
    // ("REMOVE yield= from everywhere") retired it whole —
    // the field is GONE, the parser never looks the attribute
    // up, and no demand resolution reads it, so a file
    // carrying yield= loads exactly as the same file with the
    // attribute deleted. The yield demand that remains is
    // the bundle's alone; it feeds the legacy siren leg (the
    // ACT_AS_IF presentation in DlsSirenStep) and the
    // runtime's own state lines, and since the same order it
    // steers no mod consumer: the effective-state mask is
    // deleted and every reader reads the plain native state.
    // pullover= was the third leg until 2026-11-13: his order
    // deleted the per-stage pullover permission whole, so the
    // attribute is now legacy-accepted and IGNORED — still
    // parsed into the field below (a file carrying it loads
    // exactly as before, and the value still rides the stage
    // log as data) but with no consumer: stop initiation is
    // the universal sounding rule in PulloverTick.
    int8_t muteLeg = -1;
    int8_t pullover = -1;
    // breathe= (spec §5.4): absent = On; only the exact
    // spelling "0" turns it off. A Breathe-Off stage's pattern
    // is held against the game's breathing modulation by the
    // buffer forcer (DlsForceTick in dls_mem.cpp). Does NOT by
    // itself make a mode present (§5.4.1).
    bool breatheOn = true;
    DlsSeqItem items[kDlsMaxSeqItems];
    int32_t itemCount = 0;
    void AddItem(int8_t kind, int32_t id, uint32_t seq,
                 int16_t phase = -1, int32_t color = -1) {
        if (itemCount >= kDlsMaxSeqItems) return;
        items[itemCount].kind = kind;
        items[itemCount].id = int8_t(id);
        items[itemCount].seq = seq;
        items[itemCount].phase = phase;
        items[itemCount].color = color;
        ++itemCount;
        present = true;
    }
};

struct DlsCfg {
    bool valid = false;
    int32_t lightCount = 0;
    uint32_t lightRgb[kDlsMaxLights] = {}; // 0xRRGGBB, carcols siren order
    // Phase 4 (2026-11-07): the <Stages> declaration is the
    // format switch (SirenEditor format spec §6.1). PRESENCE of
    // a well-formed declaration = the new format: 1-based stages
    // 1..8 exactly as declared, stock only where a stage
    // declares stock="1", walk = the declared stages in number
    // order, cars start OFF. ABSENCE (no declaration, or one
    // outside the grammar — a malformed declaration reads as
    // absent, whole) = LEGACY semantics in full, bit-for-bit as
    // before the migration: slots 0..3, slot 3 reserved stock,
    // undefined 0-2 canonicalized to stock, the fixed
    // {0, 1, 2, 3} walk, attach at the default stage 3. The one
    // hard declaration defect — two default="1" children —
    // rejects the FILE (ParseDlsText returns false).
    bool hasDecl = false;
    int32_t declCount = 3;      // declared stage count (legacy: 3)
    int32_t stockStageNum = 3;  // the stock stage's NUMBER
                                // (legacy: 3; declared: the
                                // stock="1" index, -1 = none)
    int32_t entryStage = 3;     // declared default=, else the
                                // stock stage, else Stage 1
                                // (legacy: 3). Carried as data:
                                // Phase 4 cars start OFF regardless;
                                // the garage audition reads it as
                                // its preview start.
    bool stageDeclared[9] = {}; // per stage NUMBER (slot 0 dead),
                                // declaration only
    DlsMode stages[9]; // slot = stage NUMBER, 1:1. Legacy files
                       // use slots 0..3 exactly as before (slot 3
                       // reserved stock, undefined 0-2 canonical
                       // stock); declared files use slots 1..8 —
                       // the stock slot (when declared) holds the
                       // canonical stock mode carrying the stock
                       // stage's parsed BEHAVIOUR fields (its light
                       // content is dormant), and a declared but
                       // undefined authored stage is NOT
                       // canonicalized (an ordinary authored stage
                       // with no items).
    int32_t cycleStage[8] = {}; // the stage cycle (stage NUMBERS):
                                // legacy = the fixed {0, 1, 2, 3};
                                // declared = the declared stages
                                // in number order.
    int32_t cycleLen = 0;       // 4 legacy; declCount declared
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
    int32_t sel = 0; // config source (1 Embedded, 2 SD file) —
                     // Phase 4: the Extra / Livelights tiers and
                     // the config cycle are gone; one embedded
                     // default per car, replaced per-car by a
                     // dls-<model>.xml in the settings folder
    int32_t stage = kDlsStageDefault; // stage NUMBER
                                  // (cfg.stages[stage]), or
                                  // kDlsStageOff when no stage
                                  // applies (§1); a legacy-config
                                  // car starts at the default stage
                                  // (above), a declared-config car
                                  // starts OFF (Phase 4)
    int32_t settingId = 0; // model's sirenSettings id (0 = none)
    uint8_t indState = 0xFF; // bit0 left, bit1 right; 0xFF untouched
};

struct DlsSirenPlan {
    bool setMuted = false;
    bool mutedValue = false;
    bool setActAsIf = false;
    bool actAsIfValue = false;
    // Phase 4: the plan's resulting PER-LEG pin state (the old
    // single bundle latch is split — mute and yield pin, lift
    // and fail-dark independently, format spec §3.4).
    bool mutePinned = false;
    bool yieldPinned = false;
    // Amendment (2026-11-07): whether an ACT_AS_IF write this
    // runtime issued (a LEGACY yield pin) is still outstanding
    // — owed its one restore write. Declared-format yield legs
    // never raise it (they hold no write); it exists so a
    // legacy pin's write is restored exactly once even when
    // the demand or the format changes underneath it.
    bool actAsIfOwed = false;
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
    int32_t mute = -1;    // Phase 4: the resolved mute demand
    int32_t yield = -1;   // the resolved yield demand (the
                          // bundle's alone since the yield=
                          // leg's 2026-11-13 retirement)
    int32_t pull = -1;    // Phase 4: the stage's pullover= leg
    int32_t breathe = 1;  // Phase 4: the stage's breathe= (1 = On)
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
// The DLS master switch (2026-11-01, his spec): a persisted
// tools-store setting, default On. Off, the player's car runs
// the stock siren only — the DLS runtime restores the table
// once and then writes nothing to the car, the stage cycle is
// inert, and only the D-pad Left hold mute toggle still acts.
bool DlsEnabled();
// The siren state the traffic stop's initiation gate and its
// blip baseline read on the officer's vehicle: the SOUNDING
// state in both DLS modes — system on AND audio on, so lights
// burning muted never initiate a stop (his DLS-Off rule of
// 2026-11-01, made universal 2026-11-13 with the per-stage
// pullover= permission's removal; before, DLS On read the
// yield-masked EFFECTIVE state here instead).
bool DlsSirenGateState(Vehicle veh, bool nativeOn,
                       bool nativeAudioOn);
// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): DLS draws no panel, but the siren state is
// the frame's context (the October CR-03 firings correlated
// with DLS stage 3). stageOut = the staged instance's
// current stage (kDlsStageOff = -1 when off); the return is
// whether the siren is sounding on the staged vehicle.
// Read-only: one native read, the same read DlsSirenTick
// makes every tick.
bool DlsCensusState(int32_t& stageOut);
void BuildEmbeddedDls(const DlsFleetModel& fm, DlsCfg& out);
// Phase 4 siren legs: resolve a stage's (mute, yield)
// demand. The mute demand comes from the mute= leg over the
// siren= bundle default source; the yield demand comes from
// the bundle alone (the yield= leg is retired, 2026-11-13 —
// no field, no parse, no leg resolution). stockStage forces
// the mute demand to Auto (his settled precedence: a Stock
// stage is Auto for mute; its bundle yield demand stays as
// resolved). Pins are -1 (Auto), 0 or 1.
void DlsSirenDemand(const DlsMode* mode, bool stockStage,
                    int32_t& mutePin, int32_t& yieldPin);
// The per-leg step (pure): while a leg is pinned AND its
// native is available, the plan writes the pin value; a leg
// whose pin lifts gets its restore write exactly once (mute
// -> the manual latent's current value; yield -> the live
// engagement). A pinned leg with a missing native is inert
// (fail-dark per leg, spec §3.4) and does not pin.
// Amendment (2026-11-07): on a DECLARED-format config
// (declaredFormat) the yield leg is mod-internal ONLY — it
// pins the runtime's yield state and NEVER writes
// ACT_AS_IF, whatever the native's availability; the game
// yields to any engaged siren and no write can change that
// while the lights run. (Retirement, 2026-11-13: the pin's
// one behavioural reader — the effective-state mask,
// DlsSirenEffectiveOn — is deleted; every mod consumer
// reads the plain native state, so a declared yield pin
// now shows only in the runtime's own state lines.)
// actAsIfOwed carries a legacy pin's outstanding write into
// the step: the plan restores it exactly once (value = the
// live engagement) on the first frame it is seen, in either
// format, then clears it.
DlsSirenPlan DlsSirenStep(int32_t mutePin, int32_t yieldPin,
                          bool mutePinned, bool yieldPinned,
                          bool manualMuted, bool sirenOn,
                          bool muteNativeOk, bool yieldNativeOk,
                          bool declaredFormat, bool actAsIfOwed);
// ELS-way tone selection (2026-11-09, probe verdict HOLD-OK +
// his ear confirmation; 5-tone ladder 2026-11-15, hardware
// verdict "Good it works" on the subsdk6 chat's 4086a663):
// LSPDNX plays NO sound and never mutes the game's voice —
// it works the game's own siren state machine through its
// real inputs (the audio entity's player-horn bit + the
// vehicle's sequential-press counter), and the game plays
// every tone from the car's own siren set (the Sapphire
// pack's sets included). Five tones: Wail -> Wail 2 ->
// Yelp -> Yelp 2 -> Priority -> Wail. Wail and Wail 2 are
// rest tones (they stay until the next tap); Yelp and
// Yelp 2 are ~8 s bursts and Priority ~4 s, all
// auto-reverting to Wail.
//   The stock FAST mux (UpdateSiren, vehicleaudioentity.cpp
//   FAST case + binary main+0x21C0C8) has exactly TWO
//   children: counter 1 -> the FAST entry (SIREN_2, Wail B),
//   counter 0 or anything else -> the WARNING entry
//   (POLICE_WARNING, Priority). The yelps ride the FAST
//   child by RE-POINTING the set's FAST slot in memory
//   (module-v89's walk, CORRECTED 2026-11-15 — the
//   unpacked-only read was the cycle failure): the
//   SoundSet at ent+0xB0 holds Sounds[] entries { Name
//   u32, Sound u32 }; the set is stored PACKED (the REL
//   blob layout: numSounds +5, Sounds[] +9), so the
//   resolve reads both the packed and the unpacked
//   counts and lets 9/11 decide (module-v893's shape).
//   Yelp writes the set's own EXTRA1 value into the
//   FAST slot, Yelp 2 the EXTRA2 value (HORN_FAST /
//   HORN_SLOW on a v3.4 RPF, which has no EXTRA items),
//   before the FAST loop is created, and the slot is
//   restored to its loaded value on every final release.
//   The playing loop resolved its sound at creation, so
//   a write while a loop plays is safe. The set metadata
//   is per set-name (shared across same-model cars), so
//   a re-point is visible to any car on that set until
//   restored — bounded by restore-on-release.
//   CORRECTION (2026-11-15): the dls.h:418 comment that
//   read "Yelp 2, Yelp B 3" as press-counter values was
//   WRONG — transcribed from the .text-patch stub design
//   (counters 2/3 -> HORN_FAST/HORN_SLOW hashes), which is
//   DEAD for this title. The stock mux sends counters 2/3
//   to the WARNING child. The true counters are 1/1/1/0
//   (Wail B / Yelp / Yelp B / Priority); the re-point, not
//   the counter, is what distinguishes the three FAST-child
//   tones. The two tables (step entry counters + hold pick)
//   are pinned to agree by the host suite.
constexpr int32_t kDlsToneWail = 0;
constexpr int32_t kDlsToneWail2 = 1;
constexpr int32_t kDlsToneYelp = 2;
constexpr int32_t kDlsToneYelp2 = 3;
constexpr int32_t kDlsTonePriority = 4;
// Burst durations (data, his logical-use model): Yelp and
// Yelp 2 ~8 s, Priority ~4 s, all reverting to Wail on the
// game clock. Wail 2 has no deadline (rest tone).
constexpr int32_t kDlsToneYelpMs = 8000;
constexpr int32_t kDlsToneYelp2Ms = 8000;
constexpr int32_t kDlsTonePriorityMs = 4000;
// The selection step's events. There is deliberately NO stage
// event: the selection persists across DLS stage changes
// because nothing about a stage change reaches this machine.
constexpr int32_t kDlsToneEvTap = 0;     // D-pad Down tap
constexpr int32_t kDlsToneEvExpired = 1; // burst deadline hit
constexpr int32_t kDlsToneEvReset = 2;   // disengage / vehicle
                                         // change / context loss
struct DlsTonePlan {
    int32_t tone = kDlsToneWail; // selection after the step
    bool enterBurst = false;     // start a burst: write
                                 // `counter` once, then hold
                                 // the horn bit asserted
    bool release = false;        // end the live burst: clear
                                 // the horn bit once and write
                                 // the counter back to 0
    bool noDeadline = false;     // entry without a deadline:
                                 // a rest tone (Wail 2) — the
                                 // burst asserts until the next
                                 // tap or reset, never expires
    int32_t counter = 0;         // press-counter value for
                                 // enterBurst (1 = the FAST
                                 // child, 0 = the WARNING /
                                 // priority child — the child
                                 // is picked at FAST loop
                                 // creation, so a burst entered
                                 // over a playing FAST loop
                                 // must release and re-enter)
    int32_t burstMs = 0;         // deadline for enterBurst
                                 // (0 when noDeadline)
};
// The selection step (pure): current tone + event -> the new
// tone and the surface action the shell owes. Tap cycles
// Wail -> Wail 2 -> Yelp -> Yelp 2 -> Priority -> Wail;
// expiry and reset both land on Wail (expiry from a rest
// tone is a no-op); any other event value is no event at
// all — the selection persists.
DlsTonePlan DlsToneStep(int32_t tone, int32_t ev);
// The L3 hold's tone (pure; his order, 2026-11-15: the
// hold sounds the CONTRAST tone for the current selection,
// never the selection itself — Yelp, unless the selection
// is already a yelp, when it sounds Priority): Wail ->
// Yelp, Wail 2 -> Yelp, Yelp -> Priority, Yelp 2 ->
// Priority, Priority -> Yelp. Any out-of-range selection
// holds Yelp. The hold tone is what the hold's counter +
// set re-point are written for (DlsToneCounterForTone /
// DlsToneFastValue over the hold tone), and the release
// edge resets the selection to Wail through the existing
// path — the hold never moves the selection. The host
// battery pins this table and its agreement with the
// step's entry counters and the re-point values.
int32_t DlsToneHoldTone(int32_t tone);
// The horn-hold pick for a tone (pure): the press-counter
// value a FAST loop created during the hold is born on.
// The three FAST-child tones all hold 1 — Wail 2, Yelp
// and Yelp 2 are distinguished by the set re-point, not
// the counter (see the header note above) — and Priority
// holds 0. Wail holds the stock FAST pick (1), the vanilla
// first-press horn, which IS the Wail 2 sound. The hold
// passes its HOLD tone through this table (see
// DlsToneHoldTone above), never the current selection —
// the 2026-11-14 "sounds at the current tone" order is
// superseded by the 2026-11-15 contrast order. The host
// battery pins this table agrees with the step's entry
// counters, so the hold can never drift from the cycle.
uint8_t DlsToneCounterForTone(int32_t tone);
// The L3 hold arm delay (pure; his order, 2026-11-15):
// the hold arms only once the press has lasted
// kDlsToneHoldArmMs — the game's own vanilla tap window
// (HistoryPressed(500), dev_ng/rage/base/src/input/
// mapper.h:349). The game's release handler fires the
// siren toggle only when the press edge is inside that
// window, so a press released before the delay is a pure
// vanilla tap and the hold never arms — no hold tone, no
// re-entry, no pending entry left behind; a press held
// past it releases outside the window, so the toggle
// cannot fire on the release. The hold tone therefore
// starts ~500 ms after the press — that delay is the
// accepted trade-off, not a defect. The host battery
// pins the boundary (499 no, 500 yes) and that an
// already-armed press never re-arms.
constexpr int32_t kDlsToneHoldArmMs = 500;
bool DlsToneHoldArmStep(int32_t heldMs, bool armed);
// The FAST-slot value a tone needs (pure; the 5-tone
// re-point, 2026-11-15 — mirrors the hardware-proven
// module walk's ToneFastValue): Wail 2 restores the loaded
// value, Yelp / Yelp 2 copy the set's own EXTRA1 / EXTRA2
// values in (HORN_FAST / HORN_SLOW on a v3.4 RPF, resolved
// at target time by the shell); Wail and Priority need no
// write and return kDlsToneFastNoWrite. The values are the
// shell's resolved copies, never hardcoded hashes — the
// names (FAST / EXTRA1 / EXTRA2) are the set's own item
// names from the game source.
constexpr uint32_t kDlsToneFastNoWrite = 0xFFFFFFFFu;
uint32_t DlsToneFastValue(int32_t tone, uint32_t origFast,
                         uint32_t yelp, uint32_t yelpB);
// The siren-off / runtime-stand-down reset gate (pure;
// 2026-11-15, the siren-off double-honk): the per-tick
// release in the siren-off and stand-down paths fires only
// when the mod owns live tone state AND the physical horn
// is not held. Otherwise the release would stomp the
// game's own horn bit on every tick while the player honks
// with the siren off — the bit clear makes UpdateSiren's
// OFF case kill the police horn sound (it lives in
// m_SirenLoop), and the input layer re-creates it the next
// frame, so the horn restarts over and over. Live = the
// selection is not Wail, or a burst is asserting, or an
// entry is pending (a counter hold implies asserting; a
// re-entry wait implies pending). A skipped reset is not
// lost state: the burst self-cleans on the release edge
// (the deferred expiry fires) or on the next live tick.
bool DlsToneOffResetStep(bool live, bool hornHeld);
// The muted tap (pure; his request, 2026-11-10): while the
// MANUAL mute is on, a D-pad Down tap is not a cycle step
// at all — it unmutes, and the selection resets to Wail.
// The plan is the whole decision (the shell performs the
// unmute through the hold's own path and the release):
// muted -> unmute + Wail, from any selection; unmuted ->
// no opinion, the tap is DlsToneStep's cycle row exactly
// as before.
struct DlsMuteTapPlan {
    bool unmute = false;        // flip the manual mute off
    int32_t tone = kDlsToneWail; // selection after the tap
};
DlsMuteTapPlan DlsMuteTapStep(bool muted, int32_t tone);
// The effective mute (pure): the tri-state resolution the
// siren runtime's own state line prints as muted= — a
// stage's mute= pin, while it holds the car, governs over
// the manual latent in BOTH directions (a forced-on pin
// mutes under a live latent-off; a forced-off pin unmutes
// under a live latent-on); unpinned, the manual latent is
// the mute. The tone tick reads its mute from this one
// resolution, never from the latent alone.
bool DlsToneMutedEff(bool mutePinned, bool muteValue,
                     bool manualMuted);
// The tone mute gate (pure; his report, 2026-11-16 — a
// non-Wail tone sounded through both mute paths): while
// the effective mute is on, any live tone state is
// cancelled — the shell performs the full release and the
// selection lands on Wail, silent. Live is the tick's own
// definition (the one the siren-off gate uses): the
// selection is not Wail, or a burst is asserting, or an
// entry is pending. Unmuted, or muted with nothing live,
// the gate has no opinion and the tick runs exactly as
// before. The mute flag alone could never do this: the
// game's FAST case never reads it (see DlsToneTick).
struct DlsToneMutePlan {
    bool cancel = false; // release the live tone state;
                         // the selection lands on Wail
};
DlsToneMutePlan DlsToneMuteStep(bool mutedEff, int32_t tone,
                                bool asserting, bool pending);
// The burst re-entry wait (pure; the 2026-11-09 re-entry
// fix). The FAST loop's child is picked at loop CREATION
// only, so a burst-to-burst step must let the playing loop
// fall before re-entering — and the fall counts only when
// the machine itself is OBSERVED back at SLOW (state 1):
// the shipped wait on any non-FAST read re-entered on
// transitions the audio update never acted on, and the old
// child kept playing (hardware + stations_4_nkyg.txt: every
// burst-enter counter perfect, the sound unchanged). The
// wait is capped: after the timeout the entry proceeds
// anyway (today's behaviour as the degrade, never a hang).
constexpr int32_t kDlsToneReenterTimeoutMs = 1000;
struct DlsToneReenter {
    bool waiting = false;  // the SLOW-observation gate is on
    int32_t counter = 0;   // press counter the entry writes
    int32_t burstMs = 0;   // burst the entry starts (the
                           // deadline runs from the entry,
                           // never from the step)
};
// Arm (or re-arm) a pending entry with its counter and
// burst. waitForSlow gates the entry on an observed SLOW;
// an arm never clears a wait already in progress — a
// retarget mid-wait swaps the counter/burst and the wait
// simply continues to the newest tone.
DlsToneReenter DlsToneReenterArm(DlsToneReenter w,
                                 int32_t counter,
                                 int32_t burstMs,
                                 bool waitForSlow);
// Cancel the wait (a step to Wail): the gate drops; the
// entry it guarded is abandoned by the caller's release.
DlsToneReenter DlsToneReenterCancel(DlsToneReenter w);
struct DlsToneReenterPlan {
    bool enter = false;    // proceed to the entry this tick
    bool sawSlow = false;  // the wait ended on observed SLOW
    bool timeout = false;  // the wait ended on the cap
};
// One tick of the wait: state is the machine's own
// m_SirenState read, elapsedMs the game-clock age of the
// wait. Observed SLOW wins over the timeout when both land
// on the same tick. No opinion when no wait is in progress.
DlsToneReenterPlan DlsToneReenterTick(DlsToneReenter w,
                                      uint32_t state,
                                      int32_t elapsedMs);
// The stage a fresh instance starts at: OFF for a declared
// config (Phase 4), the legacy default stage otherwise.
int32_t DlsInitialStage(const DlsCfg* cfg);
// The embedded default text for a model (dls_defaults.h), or
// nullptr when the model has none (ambulance / firetruk).
const char* DlsEmbeddedTextFor(const char* name, size_t& lenOut);
// Phase 4 compose (declared configs; the legacy 4-word compose
// above is untouched for legacy configs): the full record word
// set — flash, phase, start (+0x18), speed (+0x1C), tail
// (+0x24), corona (+0x28), colour (+0x38) — under the §4 steady
// recipe and the §5.4 corona rule.
void DlsComposeLightWordsV2(const DlsMode& mode, int32_t light, const uint32_t* snap, uint32_t& flash, uint32_t& phase, uint32_t& f18, uint32_t& speed, uint32_t& tail, uint32_t& corona, uint32_t& color);
void DlsComposeStageImageV2(const DlsMode& mode, const uint32_t* snap, uint32_t* img);
uint32_t DlsSteadyPeakWord(const DlsMode& mode, int32_t light, const uint32_t* snap);
uint32_t DlsScaleCoronaWord(uint32_t stockWord, int32_t hundredths);
bool DlsModeAuthorsColor(const DlsMode& mode, int32_t light);
// Phase 4 breathe forcer pures (mirrored from the SirenEditor
// forcer; definitions in dls_mem.cpp).
struct DlsForcePlan {
    uint32_t driveMask = 0;
    uint32_t stamp[kDlsMaxLights] = {};
};
void DlsForceDecide(const uint32_t seq[kDlsMaxLights], uint32_t memberMask, bool breatheOff, int32_t beat, uint32_t fresh, DlsForcePlan& plan);
int32_t DlsForceLocStep(int32_t kind, int32_t sinceOpenMs, int32_t sinceLastMs);
bool DlsForceCacheHit(uint64_t cacheBlock, uint64_t cacheVeh, int32_t cacheId, uint64_t veh, int32_t id);
bool DlsForceHeaderPlausible(uint64_t block, uint32_t h00, uint32_t h04);
bool ParseDlsText(const char* xml, size_t len, const char* model, DlsCfg& out, bool forceBind = false);
const DlsFleetModel* DlsFleetFor(const char* name);
