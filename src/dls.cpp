// LSPDNX — DLS config data: vehicle names, the embedded config,
// the XML parser and the per-model resolver.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Phase 2 DLS data/parser section).
#include "core.h"
#include "dls.h"
#include "dls_defaults.h"

// ---------- Phase 2: DLS lighting + LSPDFR station garages --------------------
// DLS (Dynamic Lighting System, by Cyan) is the plugin's ONLY lighting
// system — the ELS extras/VCF backend was removed 2026-10-17
// (StarkillerVv's call: stock cars and DLS only). Per-model DLS v2 XML
// configs define the stage patterns; applying a stage writes the
// pattern into the game's OWN global siren-settings table in memory —
// the real DLS mechanism, proven on this port by the Route B probe
// line (DLS-MEMORY.md §5q/§6, gate 4 of 4): the game's sequencer reads
// the table live per beat, so a write lands mid-flash with no
// re-trigger. The earlier natives-only build rendered the same
// patterns through DRAW_LIGHT_WITH_RANGE; that path is DELETED —
// stage application is table writes only (special head/tail/indicator
// items, which have no table slots, keep their per-step native drives
// exactly as before).
//
// Storage: a DLS config for model <name> is the flat settings file
// "dls-<name>.xml" (on SD: switch/gtav-scripthook/settings/
// lspdnx-dls-<name>.xml). An SD file wins; otherwise the embedded
// default for the model applies — since the Phase 4 migration
// (2026-11-07) the embedded defaults are the fourteen authored
// configs in dls_defaults.h, embedded verbatim (the synthesized
// template/color-group choreography they replaced is gone).
// ambulance and firetruk have NO embedded config (his pick):
// plain stock, no DLS stages. Models with no config get no
// lighting control. Malformed files degrade to the embedded
// default (or to nothing), never to a crash.
//
// Garages: each station's GaragePosition (data_tables.h) is a 12 m 3D
// zone; inside it, on duty, the vehicle selection SCENE opens
// (Phase 4): the agency's own duty-selection vehicles on a scripted
// camera at the station's GarageSpawnPosition, LSPDFR-style
// (previous LSPDNX vehicle retired when a new one is taken). While
// the scene rests on a vehicle, a frozen showroom preview of that
// model
// stands at the spawn position; Take claims the preview as the garage
// vehicle (see the garage section below).

// ----- vehicle model names ---------------------------------------------------
// Two different questions live here, with two different answers:
//
// VehicleModelKey(hash) — the BINDING name: hash -> the model's
// code name in the fleet table below (the loadout tables' vehicles
// plus the stock police set). This string is a lookup key, not a
// caption: it names the DLS config files (dls-<name>.xml), feeds
// DlsFleetFor / DlsSettingIdForModel, and is what the station
// log's diagnostics print next to the model hash. nullptr is a
// LEGITIMATE answer: the table names the emergency fleet only,
// and any ambient vehicle can be outside it — the binding
// consumers all guard for it.
//
// VehicleModelName(hash) — the DISPLAY name (StarkillerVv,
// 2026-10-19: "i want the model name of the game"): what player-
// facing text prints. Resolution order: (1) the game's own name
// for the model (below), (2) the fleet table's key, (3)
// "unlisted". It NEVER returns nullptr — the pre-2026-10-19 form
// of this function returned the raw table result, display
// consumers fed it to StrBufT::Add, and the null deref crashed
// the game twice on hardware (radar overspeed note + CompuLite
// vehicle list; AUDIT-FLAW-REGISTER CR-01/CR-02). The consumer-
// site "unlisted" guards from that fix stay in place regardless.
//
// The game's own name: VEHICLE::GET_DISPLAY_NAME_FROM_VEHICLE_
// MODEL (0x01e2429b82e280e6, registered in the host index,
// dev_ng commands_vehicle.sch:891) returns the model's name
// string. On PC that string is a GXT label other builds resolve
// through GET_LABEL_TEXT (0x7b5280eba9840c72) — but that getter
// exists in NEITHER this SDK's natives.h / native-index NOR
// dev_ng for build 2699 (the port resolves labels only inside
// its text renderer), so the chain probes for it and, on the
// expected miss, uses the display-name string itself — which is
// exactly what the the original LSPDNX did on this port: its
// computer vehicle record and radar HUD drew this native's
// result as the literal model name (upstream computer.sc:298,
// traffic.sc:1226). A result is accepted only when non-null,
// non-empty and not a missing-label sentinel ("NULL" /
// "CARNOTFOUND"); anything else falls through silently.
const VehModelName kVehicleNames[] = {
    {0x79FBB0C5u, "police"},   {0x9F05F101u, "police2"},
    {0x71FA16EAu, "police3"},  {0x8A63C7B9u, "police4"},
    {0x9C32EB57u, "police5"},  {0xFDEFAEC3u, "policeb"},
    {0x8D780D37u, "policeb2"}, {0x1B38E955u, "policet"},
    {0xA46462F7u, "policeold1"}, {0x95F4C618u, "policeold2"},
    {0x9BAA707Cu, "sheriff"},  {0x72935408u, "sheriff2"},
    {0x432EA949u, "fbi"},      {0x9DC66994u, "fbi2"},
    {0xB822A1AAu, "riot"},     {0x9B16A3B4u, "riot2"},
    {0x2C33B46Eu, "pranger"},
    {0x885F3671u, "pbus"},     {0x45D56ADAu, "ambulance"},
    {0x73920F8Eu, "firetruk"}, {0x2F03547Bu, "buzzard"},
    {0x1517D4D9u, "polmav"},   {0x4A78B890u, "polimpaler5"},
    {0x9EF6AEC7u, "poldorado"}, {0x568BD0B6u, "polimpaler6"},
    {0x8BD565B8u, "polcaracara"}, {0xB1412350u, "polterminus"},
    {0xB67633E6u, "polgauntlet"}, {0xD1E0B7D7u, "poldominator10"},
    {0x79C12D73u, "polcoquette4"}, {0x678DD3EAu, "polgreenwood"},
    {0x70B8833Au, "polfaction2"},
};
// The binding name (see the block header): the fleet table's
// code name for the model, or nullptr outside the fleet.
const char* VehicleModelKey(uint32_t hash) {
    for (const auto& e : kVehicleNames)
        if (e.hash == hash) return e.name;
    return nullptr;
}

// ----- game display names ----------------------------------------------------
// Probe + cache for tier 1 of VehicleModelName. The label-text
// getter's hash is declared for the probe: it is absent from
// this build's native tables (see the block header), so
// labelText is expected to probe false and stay unused; if a
// future host registers it, the chain resolves label -> text
// with no further change.
constexpr uint64_t kHashGetDisplayNameFromVehicleModel =
    0x01e2429b82e280e6ULL; // VEHICLE::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL
constexpr uint64_t kHashGetLabelText =
    0x7b5280eba9840c72ULL; // GET_LABEL_TEXT (not in build 2699's tables)
struct VehNameNatives {
    bool probed = false;
    bool displayName = false;
    bool labelText = false;
};
VehNameNatives g_vnn;
void ProbeVehNameNatives() {
    if (g_vnn.probed) return;
    g_vnn.probed = true;
    g_vnn.displayName =
        nativeIsAvailable(kHashGetDisplayNameFromVehicleModel);
    g_vnn.labelText = nativeIsAvailable(kHashGetLabelText);
}
// The game's string is game-owned with no documented lifetime,
// and draw-path consumers re-resolve every frame — so accepted
// names are COPIED into a small fixed cache keyed by model hash
// and every consumer composes from the copy. No display
// consumer stores the returned pointer past composition (the
// pursuit panel title, CompuTeLink rows and the radar capture
// card all build StrBufs immediately), so slot reuse can never
// corrupt a held string. gameTried is cached too: a model the game
// cannot name costs one native call per session, not one per
// frame.
constexpr int32_t kVehNameCacheSlots = 32;
constexpr int32_t kVehNameCap = 40; // bytes incl. NUL
struct VehNameCacheEntry {
    uint32_t model = 0;
    bool gameTried = false;
    bool filled = false;
    char name[kVehNameCap] = {};
};
VehNameCacheEntry g_vehNameCache[kVehNameCacheSlots];
int32_t g_vehNameCacheNext = 0;
bool VehNameStrEq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
// A game string worth printing: present, non-empty, and not a
// missing-label sentinel.
bool VehGameNameAcceptable(const char* s) {
    if (!s || !s[0]) return false;
    if (VehNameStrEq(s, "NULL")) return false;
    if (VehNameStrEq(s, "CARNOTFOUND")) return false;
    return true;
}
// Tier 1: the game's own name for the model, copied into the
// cache; nullptr when the game cannot name it (probe miss or
// an unacceptable string) — the caller falls through.
const char* VehicleGameDisplayName(uint32_t hash) {
    ProbeVehNameNatives();
    if (!g_vnn.displayName) return nullptr;
    VehNameCacheEntry* slot = nullptr;
    for (auto& e : g_vehNameCache) {
        if (e.model == hash) { slot = &e; break; }
    }
    if (slot) {
        if (slot->filled) return slot->name;
        if (slot->gameTried) return nullptr;
    } else {
        slot = &g_vehNameCache[g_vehNameCacheNext];
        g_vehNameCacheNext =
            (g_vehNameCacheNext + 1) % kVehNameCacheSlots;
        slot->model = hash;
        slot->gameTried = false;
        slot->filled = false;
        slot->name[0] = '\0';
    }
    slot->gameTried = true;
    const char* raw =
        VEHICLE::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(hash);
    const char* text = raw;
    if (raw && g_vnn.labelText) {
        // A host that registers the label getter: resolve the
        // label to its text and prefer the text when it is
        // itself acceptable.
        const char* t =
            ScriptHook::invoke<const char*>(kHashGetLabelText, raw);
        if (VehGameNameAcceptable(t)) text = t;
    }
    if (!VehGameNameAcceptable(text)) return nullptr;
    int32_t i = 0;
    while (text[i] && i < kVehNameCap - 1) {
        slot->name[i] = text[i];
        ++i;
    }
    slot->name[i] = '\0';
    slot->filled = true;
    return slot->name;
}
// The DISPLAY name (see the block header): the game's own
// name, else the fleet table's key, else "unlisted". Never
// nullptr — display consumers may compose it unguarded (their
// CR-01 guards stay, harmlessly).
const char* VehicleModelName(uint32_t hash) {
    if (const char* g = VehicleGameDisplayName(hash)) return g;
    if (const char* t = VehicleModelKey(hash)) return t;
    return "unlisted";
}

// ----- DLS data model ---------------------------------------------------------
// A DLS config is a set of named Modes. A stage mode holds sequence
// items: each binds a siren-light id (1..20, the model's carcols siren
// order) or a special id (leftHeadLight / rightHeadLight / leftTailLight
// / rightTailLight / leftIndicator / rightIndicator) to a 32-step 0/1
// sequence; bit k of the stored word is the state at step k (parser
// convention). Siren items are applied to the settings table as
// FlashSeq words, whose bit (31 - step) is the state at that step —
// the memory backend bit-reverses the parser word on the way in (the
// convention proven by probe runs 3-10). HEADLIGHT RULE
// (2026-10-18, amended 2026-10-25): Auto/absent = never authored,
// never written beyond the snapshot word; explicit items honoured
// — an EXPLICIT head/tail item in a stage mode composes its header
// sequencer word at apply (Off = 0, On = all-ones, Pattern = the
// authored word in the editor's bit convention;
// HEADTAIL-TRISTATE.md, his 2026-10-22 amendment + 2026-10-25
// order). Only the indicator specials keep
// per-step native drives, stepped on one fixed clock (kDlsStepMs), so
// a sequence is a 960 ms loop — DLS sequences are authored as absolute
// loops, offsets included, exactly like this. Modes other than the numbered stages (TA
// patterns, alley lights, door kills, brake/indicator modes, yelp) are
// parsed and counted as dormant: v1 does not drive them.


// Stage state (LIVELIGHTS-STAGE-PREP §1): a stage value is a
// stage NUMBER (0..3) indexing DlsCfg.stages 1:1, or this
// sentinel for "no stage" — the internal value for detached /
// no-config states and for DlsMemSync's no-desire calls. It is
// never a cycle destination: the stage cycle is the fixed
// 0-1-2-3 for every config (his rulings, 2026-10-24: no Off in
// the cycle at all, and all four stages always staged).
// The default stage (StarkillerVv, 2026-10-24): a car starts at
// Stage 3 — the reserved stock stage, canonical-present in every
// config (§1 final model), so the default is always valid. This
// is the state a car presents at game launch and at every attach.

// ----- embedded fleet light tables --------------------------------------------
// Light colors per model, in carcols siren-id order (id 1 first), taken
// from the port's OWN carcols (update.rpf switch/data/carcols.nmt,
// decoded) via each model's carvariations sirenSettings id:
//   police 13 "police dual lightbar"   police2 1 "police/sheriff"
//   police3 2 "police3"                police4 1 "police/sheriff"
//   sheriff 13                         sheriff2 1
//   pranger 1                          fbi/fbi2 12 "fbi"
//   ambulance 4 "ambulance"            firetruk 7 "firetruck"
//   policet 5 "police van"             policeb 6 "policebike"
//   policeold1 5                       policeold2 8 "police old"
//   riot 1
// Every stock setting defines exactly 20 lights. carcols carries no
// positions — the game resolves each light from the model's siren bone
// (siren1..siren20) at runtime, and so does the engine below.
static const DlsFleetModel kDlsFleet[] = {
    // police: setting 13 "police dual lightbar"
    { "police", {
        0xFF0A0Au, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0x000AFFu
    }, true },
    // police2: setting 1 "police/sheriff"
    { "police2", {
        0xFF0300u, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x0A0AFFu, 0xFF0300u,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u
    }, false },
    // police3: setting 2 "police3"
    { "police3", {
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u,
        0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u, 0xFFFFFFu,
        0xFFFFFFu, 0xFF0300u, 0xFF0300u, 0x0A0AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu
    }, false },
    // police4: setting 1 "police/sheriff"
    { "police4", {
        0xFF0300u, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x0A0AFFu, 0xFF0300u,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u
    }, false },
    // sheriff: setting 13 "police dual lightbar"
    { "sheriff", {
        0xFF0A0Au, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0x000AFFu
    }, false },
    // sheriff2: setting 1 "police/sheriff"
    { "sheriff2", {
        0xFF0300u, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x0A0AFFu, 0xFF0300u,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u
    }, false },
    // pranger: setting 1 "police/sheriff"
    { "pranger", {
        0xFF0300u, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x0A0AFFu, 0xFF0300u,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u
    }, false },
    // fbi: setting 12 "fbi"
    { "fbi", {
        0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u,
        0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u, 0xFFFFFFu,
        0xFFFFFFu, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x47A0FFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu
    }, false },
    // fbi2: setting 12 "fbi"
    { "fbi2", {
        0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u,
        0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u, 0xFFFFFFu,
        0xFFFFFFu, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x47A0FFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu
    }, false },
    // ambulance: setting 4 "ambulance"
    { "ambulance", {
        0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u,
        0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u,
        0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u,
        0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u, 0xFF0A00u
    }, false },
    // firetruk: setting 7 "firetruck"
    { "firetruk", {
        0xE11900u, 0xE11900u, 0xE11900u, 0xE11900u, 0xE11900u,
        0xE11900u, 0xE11900u, 0xE11900u, 0xE11900u, 0x0016FFu,
        0x0016FFu, 0xE11900u, 0xFF7B00u, 0xFF7B00u, 0xE11900u,
        0xE11900u, 0xE11900u, 0xE11900u, 0xE07800u, 0xE07800u
    }, false },
    // policet: setting 5 "police van"
    { "policet", {
        0xFF1405u, 0xFF1405u, 0xFF1405u, 0xFFFFFFu, 0x2130FFu,
        0x2130FFu, 0x2130FFu, 0x2130FFu, 0xFFFFFFu, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu
    }, false },
    // policeb: setting 6 "policebike"
    { "policeb", {
        0xFF0300u, 0x000AFFu, 0xFF0300u, 0xFF0300u, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0xFF0300u, 0xFF0300u, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu
    }, false },
    // policeold1: setting 5 "police van"
    { "policeold1", {
        0xFF1405u, 0xFF1405u, 0xFF1405u, 0xFFFFFFu, 0x2130FFu,
        0x2130FFu, 0x2130FFu, 0x2130FFu, 0xFFFFFFu, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu
    }, false },
    // policeold2: setting 8 "police old"
    { "policeold2", {
        0xFF1405u, 0x0011C9u, 0x0011C9u, 0xFF1421u, 0x2130FFu,
        0x2130FFu, 0x2130FFu, 0x007FFFu, 0xFFFFFFu, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu,
        0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu
    }, false },
    // riot: setting 1 "police/sheriff"
    { "riot", {
        0xFF0300u, 0xFF0300u, 0xFF0300u, 0x000AFFu, 0x000AFFu,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0xFF0300u, 0x000AFFu,
        0xFF0300u, 0xFF0300u, 0x000AFFu, 0x0A0AFFu, 0xFF0300u,
        0x000AFFu, 0xFF0300u, 0x000AFFu, 0x000AFFu, 0xFF0300u
    }, false },
};
// The canonical stock mode (§1 final model, generalized
// 2026-10-24): present, apply-default, zero items, extension
// fields Auto (the DlsMode default). It is the value of the
// reserved Stage 3 AND of any stage 0-2 a config does not
// define — undefined = stock, never a clone of another stage.
// Applying it is the full snapshot restore (DlsMemSync's
// wantDefault path). Every producer (parser, embedded builder)
// emits exactly this value, so all provenances hand the apply
// path one representation of "stock".
void DlsSetStockMode(DlsMode& mode) {
    mode = DlsMode{};
    mode.present = true;
    mode.applyDefaultSiren = true;
}
// The embedded default for a model (Phase 4, 2026-11-07): the
// model's staged config text from dls_defaults.h, parsed by the
// same parser every file goes through. A model with no staged
// text (ambulance, firetruk — his pick) or a text that fails to
// parse yields an invalid config: no DLS for that car.
const char* DlsEmbeddedTextFor(const char* name, size_t& lenOut) {
    lenOut = 0;
    if (!name) return nullptr;
    for (int32_t i = 0; i < kDlsDefaultCount; ++i)
        if (XmlStrEq(kDlsDefaults[i].name, name)) {
            lenOut = kDlsDefaults[i].len;
            return kDlsDefaults[i].text;
        }
    return nullptr;
}
void BuildEmbeddedDls(const DlsFleetModel& fm, DlsCfg& out) {
    out = DlsCfg{};
    size_t len = 0;
    const char* text = DlsEmbeddedTextFor(fm.name, len);
    if (!text) return;
    DlsCfg parsed;
    if (!ParseDlsText(text, len, fm.name, parsed)) return;
    parsed.lightCount = kDlsMaxLights;
    for (int32_t i = 0; i < kDlsMaxLights; ++i)
        parsed.lightRgb[i] = fm.rgb[i];
    out = parsed;
}

// ----- small hand-rolled XML reader (DLS subset) ------------------------------
// Find-based, not a DOM: sections appear once, elements don't nest
// same-named, attributes are double-quoted. Anything unexpected yields
// defaults, and a missing <Modes> yields "no DLS config" — never a crash.
char g_xmlWork[64 * 1024]; // parse scratch; also the SD read buffer

bool XmlStrEq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
bool XmlNameBoundary(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '/' ||
           c == '>' || c == '=';
}
// First OPEN tag "<name" at/after b (close tags are skipped), or nullptr.
const char* XmlFindTag(const char* b, const char* e, const char* name) {
    int32_t len = 0;
    while (name[len]) ++len;
    for (const char* p = b; p < e; ++p) {
        if (*p != '<' || p + 1 >= e || p[1] == '/') continue;
        if (p + 1 + len > e) return nullptr;
        bool ok = true;
        for (int32_t i = 0; i < len; ++i)
            if (p[1 + i] != name[i]) { ok = false; break; }
        if (ok && (p + 1 + len >= e || XmlNameBoundary(p[1 + len]))) return p;
    }
    return nullptr;
}
const char* XmlTagEnd(const char* tagB, const char* e) {
    for (const char* p = tagB; p < e; ++p)
        if (*p == '>') return p;
    return nullptr;
}
// Element span: tag = [tagB, tagE], content = [cB, cE]. Self-closing
// tags get an empty content span.
bool XmlElement(const char* b, const char* e, const char* name,
                const char*& tagB, const char*& tagE, const char*& cB,
                const char*& cE) {
    tagB = XmlFindTag(b, e, name);
    if (!tagB) return false;
    tagE = XmlTagEnd(tagB, e);
    if (!tagE) return false;
    if (tagE > tagB && tagE[-1] == '/') { // self-closing
        cB = cE = tagE;
        return true;
    }
    // Close tag "</name": search manually (XmlFindTag skips close tags).
    int32_t len = 0;
    while (name[len]) ++len;
    for (const char* p = tagE + 1; p + 2 + len <= e; ++p) {
        if (p[0] != '<' || p[1] != '/') continue;
        bool ok = true;
        for (int32_t i = 0; i < len; ++i)
            if (p[2 + i] != name[i]) { ok = false; break; }
        if (ok) {
            cB = tagE + 1;
            cE = p;
            return true;
        }
    }
    return false;
}
bool XmlAttr(const char* tagB, const char* tagE, const char* name, char* out,
             int32_t cap) {
    int32_t len = 0;
    while (name[len]) ++len;
    for (const char* p = tagB; p + len < tagE; ++p) {
        if (!(p == tagB || p[-1] == ' ' || p[-1] == '\t')) continue;
        bool ok = true;
        for (int32_t i = 0; i < len; ++i)
            if (p[i] != name[i]) { ok = false; break; }
        if (!ok) continue;
        const char* q = p + len;
        while (q < tagE && (*q == ' ' || *q == '\t')) ++q;
        if (q >= tagE || *q != '=') continue;
        ++q;
        while (q < tagE && (*q == ' ' || *q == '\t')) ++q;
        if (q >= tagE || (*q != '"' && *q != '\'')) continue;
        const char quote = *q++;
        int32_t w = 0;
        while (q < tagE && *q != quote) {
            if (w < cap - 1) out[w++] = *q;
            ++q;
        }
        out[w] = '\0';
        return true;
    }
    return false;
}
int32_t XmlAtoi(const char* s) {
    int32_t sign = 1, v = 0;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '-') { sign = -1; ++s; }
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); ++s; }
    return sign * v;
}
bool XmlBool(const char* s) {
    while (*s == ' ' || *s == '\t') ++s;
    if (s[0] == '1' && s[1] == '\0') return true;
    // case-insensitive "true"
    const char* t = "true";
    for (int32_t i = 0; i < 4; ++i) {
        char c = s[i];
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        if (c != t[i]) return false;
    }
    return true;
}
bool XmlAttrBool(const char* tb, const char* te, const char* name, bool& out) {
    char v[16];
    if (!XmlAttr(tb, te, name, v, sizeof v)) return false;
    out = XmlBool(v);
    return true;
}

// ----- DLS v2 XML parser --------------------------------------------------------
// Accepts the v2 schema subset the engine drives: <Model vehicles="...">
// and <Modes> holding <Mode name="..."
// [apply_default_siren_settings="true"]> with <Sequences><Item id="..."
// sequence="..."/></Sequences>. Item ids may be comma lists
// ("11,12,13,14", "leftHeadLight,rightHeadLight,1,6") and may name the
// special lights. Which modes are the cyclable stages comes from the
// file's own Stages control group (see DlsStageCycleNames); without one
// the conventional Stage 1/2/3 names apply. Everything else in a PC
// config — <Audio>, TA / alley / door-kill / brake / indicator modes,
// <Yield>, <Triggers>, <Requirements> — is parsed past and counted, so
// real PC DLS files drop in unmodified.
const DlsFleetModel* DlsFleetFor(const char* name) {
    if (!name) return nullptr;
    for (const DlsFleetModel& fm : kDlsFleet)
        if (XmlStrEq(fm.name, name)) return &fm;
    return nullptr;
}
// Model name -> carcols sirenSettings id: the settings-table block a
// model's stages write into (same provenance as the fleet table's
// comment block and the probe line's model table; build.sh's
// signature audit cross-checks this table against both). A model
// with no id has no block to write — the memory backend leaves it
// dark even when a config resolves for it.
struct DlsModelSetting {
    const char* name;
    int32_t id;
};
static const DlsModelSetting kDlsModelSettings[] = {
    { "police", 13 }, { "police2", 1 }, { "police3", 2 },
    { "police4", 1 }, { "sheriff", 13 }, { "sheriff2", 1 },
    { "pranger", 1 }, { "fbi", 12 }, { "fbi2", 12 },
    { "ambulance", 4 }, { "firetruk", 7 }, { "policet", 5 },
    { "policeb", 6 }, { "policeold1", 5 }, { "policeold2", 8 },
    { "riot", 1 },
};
int32_t DlsSettingIdForModel(const char* name) {
    if (!name) return 0;
    for (const auto& e : kDlsModelSettings)
        if (XmlStrEq(e.name, name)) return e.id;
    return 0;
}
int8_t DlsKindForName(const char* s) {
    if (XmlStrEq(s, "leftHeadLight")) return kDlsHeadL;
    if (XmlStrEq(s, "rightHeadLight")) return kDlsHeadR;
    if (XmlStrEq(s, "leftTailLight")) return kDlsTailL;
    if (XmlStrEq(s, "rightTailLight")) return kDlsTailR;
    if (XmlStrEq(s, "leftIndicator")) return kDlsIndL;
    if (XmlStrEq(s, "rightIndicator")) return kDlsIndR;
    return -1;
}
uint32_t DlsParseSequence(const char* s) {
    uint32_t bits = 0;
    for (int32_t i = 0; i < 32 && s[i]; ++i)
        if (s[i] == '1') bits |= (1u << i);
    return bits;
}
// The phase="..." attribute's value -> the phase in hundredths of
// a radian (0..628), or -1 when the text carries none (malformed,
// out of range, or finer precision reads as absent — the failure
// mode an unknown spelling had under the v19/v20 exact-match
// table this replaces). The eleven v19/v20 lattice spellings are
// accepted first and normalize to their nearest hundredth; any
// other text must be a strict decimal in [0, 6.28] with at most
// two decimal places (a whole hundredth). Ported verbatim from
// the Livelights editor (its v21 patch) so the mod and the editor
// read the same file the same way.
int16_t DlsPhaseHundredthsForText(const char* s) {
    if (XmlStrEq(s, "0.5236")) return 52;
    if (XmlStrEq(s, "1.0472")) return 105;
    if (XmlStrEq(s, "1.5708")) return 157;
    if (XmlStrEq(s, "2.0944")) return 209;
    if (XmlStrEq(s, "2.618")) return 262;
    if (XmlStrEq(s, "3.1416")) return 314;
    if (XmlStrEq(s, "3.6652")) return 367;
    if (XmlStrEq(s, "4.1888")) return 419;
    if (XmlStrEq(s, "4.7124")) return 471;
    if (XmlStrEq(s, "5.236")) return 524;
    if (XmlStrEq(s, "5.7596")) return 576;
    int32_t whole = 0, ndig = 0;
    const char* p = s;
    while (*p >= '0' && *p <= '9') {
        whole = whole * 10 + (*p - '0');
        ++ndig; ++p;
        if (whole > 628) return -1;  // also caps the run
    }
    if (ndig == 0) return -1;
    int32_t frac = 0;
    if (*p == '.') {
        ++p;
        int32_t fdig = 0;
        while (*p >= '0' && *p <= '9') {
            frac = frac * 10 + (*p - '0');
            ++fdig; ++p;
            if (fdig > 2) return -1;  // finer precision
        }
        if (fdig == 0) return -1;
        if (fdig == 1) frac *= 10;
    }
    if (*p != '\0') return -1;
    const int32_t h = whole * 100 + frac;
    if (h > 628) return -1;
    return int16_t(h);
}
// The steady= list — comma-separated 1-based light ids -> the
// set bitmask (bit i = light i+1); stray text is skipped, the
// id-list leniency of DlsAddItemIds. Ported from the editor.
void DlsParseSteadyList(const char* s, uint32_t& bits) {
    bits = 0;
    const char* p = s;
    while (*p) {
        if (*p < '0' || *p > '9') { ++p; continue; }
        int32_t v = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            ++p;
        }
        if (v >= 1 && v <= 20) bits |= 1u << uint32_t(v - 1);
    }
}
// A strict decimal float for steadyf= — digits with one optional
// fraction (<= 6 places), no sign, no exponent; anything else
// reads as absent (the caller keeps the 2.0 default). Ported
// from the editor.
bool DlsParseDecimalFloat(const char* s, float& out) {
    const char* p = s;
    double whole = 0.0;
    int32_t ndig = 0;
    while (*p >= '0' && *p <= '9') {
        whole = whole * 10.0 + double(*p - '0');
        ++ndig; ++p;
        if (whole > 1000.0) return false;
    }
    if (ndig == 0) return false;
    double frac = 0.0, scale = 1.0;
    if (*p == '.') {
        ++p;
        int32_t fdig = 0;
        while (*p >= '0' && *p <= '9') {
            frac = frac * 10.0 + double(*p - '0');
            scale *= 10.0;
            ++fdig; ++p;
            if (fdig > 6) return false;
        }
        if (fdig == 0) return false;
    }
    if (*p != '\0') return false;
    out = float(whole + frac / scale);
    return true;
}
// ----- Phase 4: the SirenEditor format's value parsers --------------------------
// Mirrored from the editor (its dls.cpp) so both readers agree on
// every file, spelling for spelling.
// A tri-state leg value: "1" / "true" -> 1, "0" -> 0, anything
// else (incl. absent, handled by the caller) -> -1 (no opinion).
int8_t DlsParseLegStr(const char* s) {
    if (XmlStrEq(s, "1") || XmlStrEq(s, "true")) return 1;
    if (XmlStrEq(s, "0")) return 0;
    return -1;
}
int8_t DlsParseLegAttr(const char* tb, const char* te, const char* name) {
    char v[16];
    if (!XmlAttr(tb, te, name, v, sizeof v)) return -1;
    return DlsParseLegStr(v);
}
// color="RRGGBB": exactly six hex digits -> 0xRRGGBB, else -1.
int32_t DlsParseHexColor(const char* s) {
    int32_t v = 0;
    for (int32_t i = 0; i < 6; ++i) {
        const char c = s[i];
        int32_t d = -1;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        if (d < 0) return -1;
        v = (v << 4) | d;
    }
    return s[6] == '\0' ? v : -1;
}
// brightness="N" (hundredths, Phase 4 range 0..1000): the
// editor's saturating accumulator — a long digit string stays
// out of range instead of wrapping back into it; 0 is an
// authored value, distinct from absent (-1).
int32_t DlsParseBrightnessValue(const char* s) {
    int32_t v = 0;
    bool any = false;
    for (const char* p = s; *p >= '0' && *p <= '9'; ++p) {
        if (v <= 1000) v = v * 10 + (*p - '0');
        any = true;
    }
    return (any && v <= 1000) ? v : -1;
}
// The <Stages> declaration (format spec §6.1/§6.4) — the format
// switch, mirrored from the editor's DlsParseStagesDecl: the
// count IS the number of <Stage> children (no count attribute);
// each child names index=, at most one stock="1", at most one
// default="1". Return: 1 = a declaration was read (out's decl
// fields are set); 0 = absent — no element, or one outside the
// grammar (a malformed declaration reads as absent, whole, and
// the file falls back to legacy semantics); -1 = the file is
// REJECTED (two default="1" children — the one hard defect).
// The pre-removal form {0..n-1} is accepted with Stage 0 dropped
// whole (its stock/default naming drops with it); a declaration
// of Stage 0 alone reads absent.
int32_t DlsParseStagesDecl(const char* b, const char* e, DlsCfg& out) {
    const char *tb, *te, *cb, *ce;
    if (!XmlElement(b, e, "Stages", tb, te, cb, ce)) return 0;
    bool seen[9] = {};
    int32_t count = 0, stock = -1, dflt = -1;
    const char* scan = cb;
    while (scan < ce) {
        const char* sb = XmlFindTag(scan, ce, "Stage");
        if (!sb) break;
        const char* se = XmlTagEnd(sb, ce);
        if (!se) break;
        char v[16];
        if (!XmlAttr(sb, se, "index", v, sizeof v)) return 0;
        const int32_t idx = XmlAtoi(v);
        if (idx < 0 || idx > 8 || seen[idx]) return 0;
        seen[idx] = true;
        ++count;
        if (DlsParseLegAttr(sb, se, "stock") == 1) {
            if (stock >= 0) return 0; // a second stock: not a decl
            stock = idx;
        }
        if (DlsParseLegAttr(sb, se, "default") == 1) {
            if (dflt >= 0) return -1; // two defaults: reject file
            dflt = idx;
        }
        scan = se;
    }
    if (count <= 0) return 0;
    // Form check: new form = exactly {1..count}; pre-removal
    // form = exactly {0..count-1} (Stage 0 dropped). Mixed or
    // gapped = not a declaration.
    bool newForm = true, zeroForm = true;
    for (int32_t i = 0; i < count; ++i) {
        if (!seen[i + 1]) newForm = false;
        if (!seen[i]) zeroForm = false;
    }
    if (newForm) {
        out.declCount = count;
        out.stockStageNum = stock;
    } else if (zeroForm) {
        if (count == 1) return 0; // Stage 0 alone: no declaration
        out.declCount = count - 1;
        out.stockStageNum = stock == 0 ? -1 : stock;
        if (dflt == 0) dflt = -1;
    } else {
        return 0;
    }
    out.hasDecl = true;
    for (int32_t n = 1; n <= out.declCount; ++n)
        out.stageDeclared[n] = true;
    out.entryStage = dflt >= 0 ? dflt
                     : out.stockStageNum >= 0 ? out.stockStageNum
                                              : 1;
    return 1;
}
int32_t XmlStrLen(const char* s) {
    int32_t n = 0;
    while (s[n]) ++n;
    return n;
}
// Comma-list membership for <Model vehicles="a, b, c">, space-tolerant.
bool DlsModelListed(const char* vehicles, const char* model) {
    const char* p = vehicles;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == ',') ++p;
        const char* q = p;
        while (*q && *q != ',') ++q;
        const char* e = q;
        while (e > p && (e[-1] == ' ' || e[-1] == '\t')) --e;
        bool same = (e - p) == int32_t(XmlStrLen(model));
        if (same)
            for (const char* a = p; a < e; ++a)
                if (*a != model[a - p]) { same = false; break; }
        if (same) return true;
        p = *q ? q + 1 : q;
    }
    return false;
}
void DlsAddItemIds(DlsMode& mode, const char* ids, uint32_t seq,
                   int16_t phase = -1, int32_t color = -1) {
    // One Item's id attribute: a single id or a comma list; every id
    // in the list shares the item's sequence (DLS semantics) — and
    // its phase / colour, when the Item carries them (the editor's
    // rule).
    const char* p = ids;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == ',') ++p;
        if (!*p) break;
        const char* q = p;
        while (*q && *q != ',') ++q;
        const char* e = q;
        while (e > p && (e[-1] == ' ' || e[-1] == '\t')) --e;
        char tok[32];
        int32_t w = 0;
        for (const char* a = p; a < e && w < 31; ++a) tok[w++] = *a;
        tok[w] = '\0';
        if (tok[0] >= '0' && tok[0] <= '9') {
            const int32_t id = XmlAtoi(tok);
            if (id >= 1 && id <= kDlsMaxLights)
                mode.AddItem(kDlsSiren, id, seq, phase, color);
        } else {
            const int8_t kind = DlsKindForName(tok);
            if (kind >= 0) mode.AddItem(kind, 0, seq, phase, color);
        }
        p = *q ? q + 1 : q;
    }
}
// The stage cycle a DLS config declares for itself:
// <ControlGroups><ControlGroup cycle="CYCLE_STAGES"> (the group the
// CYCLE_STAGES control drives; name="Stages" accepted as the fallback
// signal) holds a <Modes> list naming the walked modes IN ORDER. An
// entry may be a comma list ("Stage 2, TA Diverge" in DLS's own
// template): the FIRST name is the stage for that slot, the rest are
// overlays DLS layers on top — not stored here; those modes still
// count as dormant when the <Modes> scan meets their definitions.
// Fills up to `cap` slot names and returns how many (0 = no declared
// cycle: the caller falls back to the Stage 1/2/3 names).
int32_t DlsStageCycleNames(const char* b, const char* e, char names[][48],
                           int32_t cap) {
    const char *gb, *ge, *gcb, *gce;
    if (!XmlElement(b, e, "ControlGroups", gb, ge, gcb, gce)) return 0;
    int32_t count = 0;
    bool have = false;
    const char* scan = gcb;
    while (scan < gce && !have) {
        const char* cb2 = XmlFindTag(scan, gce, "ControlGroup");
        if (!cb2) break;
        const char* ce2 = XmlTagEnd(cb2, gce);
        if (!ce2) break;
        const char *etb, *ete, *ecb, *ece;
        if (!XmlElement(cb2, gce, "ControlGroup", etb, ete, ecb, ece))
            break;
        char cyc[24], gname[24];
        const bool cycOk =
            XmlAttr(cb2, ce2, "cycle", cyc, sizeof cyc) &&
            XmlStrEq(cyc, "CYCLE_STAGES");
        const bool nameOk =
            XmlAttr(cb2, ce2, "name", gname, sizeof gname) &&
            XmlStrEq(gname, "Stages");
        if (cycOk || nameOk) {
            const char *mb2, *me2, *mcb, *mce;
            if (XmlElement(ecb, ece, "Modes", mb2, me2, mcb, mce)) {
                const char* iscan = mcb;
                while (iscan < mce && count < cap) {
                    const char* ib = XmlFindTag(iscan, mce, "Mode");
                    if (!ib) break;
                    const char* ie = XmlTagEnd(ib, mce);
                    if (!ie) break;
                    // The entry is the element's TEXT ("Stage 1"),
                    // possibly with attributes on the tag; a
                    // self-closing entry has no text and is skipped.
                    const char *xtb, *xte, *xcb, *xce;
                    if (XmlElement(ib, mce, "Mode", xtb, xte, xcb, xce) &&
                        xcb < xce) {
                        const char* p = xcb;
                        while (p < xce && (*p == ' ' || *p == '\t' ||
                                           *p == '\r' || *p == '\n'))
                            ++p;
                        const char* q = p;
                        while (q < xce && *q != ',') ++q;
                        const char* tend = q;
                        while (tend > p && (tend[-1] == ' ' ||
                                            tend[-1] == '\t' ||
                                            tend[-1] == '\r' ||
                                            tend[-1] == '\n'))
                            --tend;
                        int32_t w = 0;
                        for (const char* a = p; a < tend && w < 47; ++a)
                            names[count][w++] = *a;
                        names[count][w] = '\0';
                        if (w > 0) ++count;
                    }
                    iscan = ie;
                }
            }
            have = count > 0;
        }
        scan = ece;
    }
    return have ? count : 0;
}
// A stage name is exactly "Stage " + a decimal number — the
// numbered-stage model (LIVELIGHTS-STAGE-PREP §1): the number IS
// the slot (DlsCfg.stages[n]) and the identity the runtime walks.
// Names that are not numbered stages ("Stage 10", "Stage X",
// "TA Left") are not stages at all. The range is the format's
// 0..8; the LEGACY landing additionally caps at 3 (its slot
// model), the declared landing checks membership instead.
bool DlsStageNumberForName(const char* name, int32_t& num) {
    if (!name) return false;
    const char* p = name;
    const char prefix[] = "Stage ";
    for (int32_t i = 0; prefix[i]; ++i)
        if (p[i] != prefix[i]) return false;
    p += 6;
    if (*p < '0' || *p > '9') return false;
    int32_t v = 0;
    while (*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        ++p;
    }
    if (*p != '\0' || v > 8) return false;
    num = v;
    return true;
}
bool ParseDlsText(const char* xml, size_t len, const char* model,
                  DlsCfg& out, bool forceBind) {
    out = DlsCfg{};
    const char* b = xml;
    const char* e = xml + len;
    const char *mtb, *mte;
    if ((mtb = XmlFindTag(b, e, "Model")) != nullptr) {
        mte = XmlTagEnd(mtb, e);
        if (!mte) return false;
        char veh[160];
        // forceBind is the (retired) Extra configs' rule: a
        // universal file's own <Model vehicles> list is ignored
        // and the file binds to the model it is applied to. No
        // caller passes it since the tiers died (Phase 4); the
        // parameter stays for signature stability.
        if (!forceBind &&
            XmlAttr(mtb, mte, "vehicles", veh, sizeof veh) &&
            !DlsModelListed(veh, model))
            return false; // the file is for other models
    }
    out.hasAudio = XmlFindTag(b, e, "Audio") != nullptr;
    // Phase 4: the <Stages> declaration is parsed BEFORE the
    // modes — its presence is the format switch (§6.1). A
    // rejected declaration (two defaults) rejects the file.
    const int32_t declForm = DlsParseStagesDecl(b, e, out);
    if (declForm < 0) return false;
    const bool declared = declForm > 0;
    // Which MODES land:
    //  - LEGACY (no declaration): the file's own Stages control
    //    group when it declares one (a defined mode it does not
    //    list is dormant); without one, any mode named as a
    //    numbered stage 0..3 lands. Stage 3 is RESERVED (§1
    //    final model): a Stage 3 mode's content is ignored
    //    outright and the slot is canonicalized after the loop.
    //  - DECLARED: a numbered mode lands iff its number is
    //    declared (1..8). A "Stage 0" mode never lands (dropped
    //    whole, counted dormant). The declared STOCK stage's
    //    mode contributes its BEHAVIOUR attributes only — its
    //    light content is dormant (§6.2) — and the slot is
    //    canonicalized after the loop with those fields kept.
    char cycleNames[4][48];
    const int32_t cycleCount =
        declared ? 0 : DlsStageCycleNames(b, e, cycleNames, 4);
    bool definedStage[9] = {}; // a <Mode> claimed this stage number
    bool stage3ModeSeen = false; // legacy: a Stage 3 mode declared
                                 // stage 3 (content ignored)
    bool stockModeSeen = false;  // declared: the stock stage's
                                 // mode element was seen
    const char *tb, *te, *cb, *ce;
    if (!XmlElement(b, e, "Modes", tb, te, cb, ce)) return false;
    const char* scan = cb;
    while (scan < ce) {
        const char* mb = XmlFindTag(scan, ce, "Mode");
        if (!mb) break;
        const char* me = XmlTagEnd(mb, ce);
        if (!me) break;
        char name[48];
        if (!XmlAttr(mb, me, "name", name, sizeof name)) {
            scan = me;
            continue;
        }
        // This mode's own span (the open tag at mb is the first "Mode"
        // in the remaining span, so a fresh element search lands on it).
        const char *etb, *ete, *ecb, *ece;
        if (!XmlElement(mb, ce, "Mode", etb, ete, ecb, ece)) break;
        int32_t stageIdx = -1;
        int32_t num = -1;
        const bool numbered = DlsStageNumberForName(name, num);
        if (declared) {
            if (numbered && num >= 1 && num <= 8 &&
                out.stageDeclared[num])
                stageIdx = num;
        } else if (cycleCount > 0) {
            // The declared group is authoritative for which MODES
            // land: a defined mode it does not list is dormant,
            // even one named like a stage. The slot is the
            // stage's NUMBER (legacy range 0..3).
            for (int32_t i = 0; i < cycleCount; ++i)
                if (XmlStrEq(name, cycleNames[i])) {
                    if (numbered && num <= 3) stageIdx = num;
                    break;
                }
        } else {
            if (numbered && num <= 3) stageIdx = num;
        }
        if (stageIdx < 0) {
            ++out.dormantModes; // TA / alley / yelp / brakes / ...,
                                // an undeclared numbered mode, or a
                                // dropped "Stage 0" mode (Phase 4)
        } else if (!declared && stageIdx == 3) {
            // RESERVED (§1 final model): a Stage 3 mode's content
            // — items and attributes alike — is IGNORED, counted
            // with the dormant modes so the drop stays visible in
            // diagnostics. The declaration still counts (it feeds
            // validity via stage3ModeSeen below), and the slot
            // itself is canonicalized after the loop.
            definedStage[3] = true;
            stage3ModeSeen = true;
            ++out.dormantModes;
        } else {
            definedStage[stageIdx] = true;
            const bool stockMode =
                declared && stageIdx == out.stockStageNum;
            if (stockMode) stockModeSeen = true;
            DlsMode& mode = out.stages[stageIdx];
            bool ads = false;
            if (XmlAttrBool(mb, me, "apply_default_siren_settings", ads))
                mode.applyDefaultSiren = ads;
            // Per-stage extension attributes (§§2/4/5). siren=
            // parses here; its runtime is DlsSirenTick (§2,
            // released 2026-10-25).
            char ext[24];
            if (XmlAttr(mb, me, "siren", ext, sizeof ext))
                mode.siren = XmlStrEq(ext, "off") ? 1 : 0;
            // Phase 4 legs (§3): mute= / pullover= are
            // tri-state with exact-match discipline; breathe=
            // turns off only on the exact spelling "0". Parsed
            // in both formats (the editor parses them
            // unconditionally; legacy files carry none).
            // pullover= keeps parsing into its field as legacy
            // data only — its one consumer, the per-stage
            // initiation permission, was deleted 2026-11-13
            // (his order; initiation is the sounding rule now),
            // so the stored value decides nothing. yield= is
            // NOT parsed at all (retired the same day, his
            // order: the field, the leg resolution and the
            // effective-state mask are all removed) — no code
            // path looks the attribute up, so a file carrying
            // it loads exactly as the same file with it
            // deleted, and no stored value can resurrect it.
            mode.muteLeg = DlsParseLegAttr(mb, me, "mute");
            mode.pullover = DlsParseLegAttr(mb, me, "pullover");
            if (XmlAttr(mb, me, "breathe", ext, sizeof ext))
                mode.breatheOn = !XmlStrEq(ext, "0");
            if (!stockMode) {
                if (XmlAttr(mb, me, "bpm", ext, sizeof ext)) {
                    int32_t v = 0;
                    bool any = false;
                    for (const char* p = ext; *p >= '0' && *p <= '9'; ++p) {
                        v = v * 10 + (*p - '0');
                        any = true;
                    }
                    if (any && v > 0) mode.bpm = v;
                }
                if (XmlAttr(mb, me, "tails", ext, sizeof ext)) {
                    if (XmlStrEq(ext, "off")) mode.tails = 1;
                    else if (XmlStrEq(ext, "on")) mode.tails = 2;
                }
                // The Livelights v22 attributes: steady= /
                // steadyon= / steadyf= / brightness= / boost= —
                // the stage's steady pair + recipe float, its RGB
                // brightness (hundredths; Phase 4 range 0..1000,
                // the editor's saturating parse) and its BPM
                // boost slot. Absence = defaults. The parse rules
                // mirror the editor's exactly (incl. its master
                // fallback: a set with no steadyon= implies the
                // master), so both readers agree on every file.
                {
                    char sext[64];
                    if (XmlAttr(mb, me, "steady", sext, sizeof sext)) {
                        mode.steadyNamed = true;
                        DlsParseSteadyList(sext, mode.steadySet);
                    }
                    if (XmlAttr(mb, me, "steadyon", sext, sizeof sext)) {
                        mode.steadyNamed = true;
                        mode.steadyOn =
                            XmlStrEq(sext, "1") || XmlStrEq(sext, "true");
                    } else if (mode.steadySet != 0) {
                        mode.steadyOn = true;  // a set implies its
                        // master when the file does not say otherwise
                    }
                    if (XmlAttr(mb, me, "steadyf", sext, sizeof sext)) {
                        float fv = 0.0f;
                        if (DlsParseDecimalFloat(sext, fv)) {
                            mode.steadyF18 = fv;
                            mode.steadyNamed = true;
                        }
                    }
                    if (XmlAttr(mb, me, "brightness", sext,
                                sizeof sext))
                        mode.brightness =
                            DlsParseBrightnessValue(sext);
                    if (XmlAttr(mb, me, "boost", sext, sizeof sext) &&
                        XmlStrEq(sext, "3520"))
                        mode.boost = true;
                    // v23: pin= / pintimes= — the stage's buffer
                    // pin + its times mode. Exact spellings only;
                    // anything else reads as absent (pin Off /
                    // times Clock), the editor's rule verbatim.
                    if (XmlAttr(mb, me, "pin", sext, sizeof sext)) {
                        if (XmlStrEq(sext, "on")) {
                            mode.pin = true;
                            mode.pinNamed = true;
                        } else if (XmlStrEq(sext, "off")) {
                            mode.pin = false;
                            mode.pinNamed = true;
                        }
                    }
                    if (XmlAttr(mb, me, "pintimes", sext,
                                sizeof sext)) {
                        if (XmlStrEq(sext, "fresh")) {
                            mode.pinClock = false;
                            mode.pinNamed = true;
                        } else if (XmlStrEq(sext, "clock")) {
                            mode.pinClock = true;
                            mode.pinNamed = true;
                        }
                    }
                }
                const char *stb, *ste, *scb, *sce;
                if (XmlElement(ecb, ece, "Sequences", stb, ste, scb, sce)) {
                    const char* iscan = scb;
                    while (iscan < sce) {
                        const char* ib = XmlFindTag(iscan, sce, "Item");
                        if (!ib) break;
                        const char* ie = XmlTagEnd(ib, sce);
                        if (!ie) break;
                        char ids[96], seq[40];
                        if (XmlAttr(ib, ie, "id", ids, sizeof ids) &&
                            XmlAttr(ib, ie, "sequence", seq, sizeof seq)) {
                            // The light's phase / colour attributes
                            // ride its Item (absent = Stock);
                            // comma-list ids share them, like the
                            // sequence.
                            char phb[16];
                            int16_t ph = -1;
                            if (XmlAttr(ib, ie, "phase", phb, sizeof phb))
                                ph = DlsPhaseHundredthsForText(phb);
                            char cb2[16];
                            int32_t col = -1;
                            if (XmlAttr(ib, ie, "color", cb2, sizeof cb2))
                                col = DlsParseHexColor(cb2);
                            DlsAddItemIds(mode, ids,
                                          DlsParseSequence(seq), ph,
                                          col);
                        }
                        iscan = ie;
                    }
                }
            }
            // Presence: legacy keeps its rule verbatim (incl.
            // the boost / pin terms); declared files use the
            // unified §5.4.1 rule (items, apply-default, any
            // steady attribute, brightness, or any leg —
            // mute= / pullover=; yield= counts for nothing
            // since its retirement, so a mode carrying only
            // yield= reads as the same mode with it deleted).
            if (declared) {
                if (mode.itemCount > 0 || mode.applyDefaultSiren ||
                    mode.steadyNamed || mode.brightness >= 0 ||
                    mode.muteLeg >= 0 || mode.pullover >= 0)
                    mode.present = true;
            } else {
                if (mode.itemCount > 0 || mode.applyDefaultSiren ||
                    mode.steadyNamed || mode.brightness >= 0 || mode.boost ||
                    mode.pinNamed)
                    mode.present = true;
            }
        }
        scan = ece;
    }
    if (declared) {
        // The declared walk: the declared stages in number
        // order (§6.1) — tap at the last wraps to Stage 1.
        out.cycleLen = out.declCount;
        for (int32_t i = 0; i < out.declCount; ++i)
            out.cycleStage[i] = i + 1;
        // Validity (captured before canonicalization): any
        // stage carrying content, the stock stage's mode seen,
        // or a stock stage declared at all (§6.2 — the declared
        // stock stage is itself a real, applicable stage).
        bool anyPresent = false;
        for (int32_t n = 1; n <= 8; ++n)
            if (out.stages[n].present) anyPresent = true;
        out.valid = anyPresent || stockModeSeen ||
                    out.stockStageNum >= 0;
        // The stock stage canonicalizes like the legacy
        // reserved slot — full snapshot restore on apply — but
        // its parsed BEHAVIOUR fields survive (§6.2 amendment:
        // the mute leg and breathe= on the stock stage are
        // live, not dormant; only its light content is.
        // pullover= rides the same carry as parsed legacy
        // data — since 2026-11-13 it has no reader to be live
        // for. yield= rode it too until the same day; its
        // field is gone, so there is nothing left to carry.)
        if (out.stockStageNum >= 0) {
            DlsMode& sm = out.stages[out.stockStageNum];
            const int8_t siren = sm.siren, mute = sm.muteLeg,
                         pull = sm.pullover;
            const bool breathe = sm.breatheOn;
            DlsSetStockMode(sm);
            sm.siren = siren;
            sm.muteLeg = mute;
            sm.pullover = pull;
            sm.breatheOn = breathe;
        }
        return out.valid;
    }
    // The cycle (§1, amended 2026-10-24): ALWAYS the fixed
    // {0, 1, 2, 3} in number order, for every legacy config —
    // the declared Stages group no longer governs membership or
    // walk order (it was still parsed above: it gates which
    // modes land in the slots). DlsStageStep walks this cycle.
    out.cycleStage[0] = 0;
    out.cycleStage[1] = 1;
    out.cycleStage[2] = 2;
    out.cycleStage[3] = 3;
    out.cycleLen = 4;
    // Validity is content-driven, and it is captured BEFORE the
    // canonicalization below: stages 0-2 carrying content, or a
    // declared Stage 3 (stock is a real, applicable stage — a
    // file whose only stage is a Stage 3 mode was valid before
    // this rule and stays valid; the ignore never invalidates).
    // A canonical stock slot must not confer validity by itself,
    // or every file with a <Modes> element would parse as a
    // config (the §1 rule for stage 3, now for all slots).
    const bool contentValid = out.stages[0].present ||
                              out.stages[1].present ||
                              out.stages[2].present || stage3ModeSeen;
    // Canonicalization (§1 final model, generalized 2026-10-24):
    // whatever any Stage 3 mode carried was ignored in the loop
    // above, and any stage 0-2 the config does not define stands
    // as STOCK — every such slot ends as the canonical stock
    // mode, byte-identical to what BuildEmbeddedDls emits, so
    // file and embedded configs hand DlsMemSync the same value
    // and applying an undefined stage is the full snapshot
    // restore, identical in kind to Stage 3. The parser does NOT
    // synthesize copies of defined stages: undefined = stock.
    // The slots are set even for stages no group declares: a
    // stock stage means stock wherever it is reached (the fleet
    // walk reads the slots directly).
    for (int32_t n = 0; n < 3; ++n)
        if (!definedStage[n]) DlsSetStockMode(out.stages[n]);
    DlsSetStockMode(out.stages[3]);
    out.valid = contentValid;
    return out.valid;
}

// ----- DLS resolution -------------------------------------------------------------
// Phase 4 (2026-11-07): the tiers are gone. Resolution is
// exactly two sources: a per-car SD file "dls-<model>.xml" in
// the settings folder (source 1, sel 2 = SD file) wins; else the
// model's embedded default (source 2, sel 1 = Embedded) — the
// fourteen staged configs in dls_defaults.h. A model with
// neither (ambulance / firetruk carry no embedded default) has
// no DLS config and gets no lighting control. The XML carries
// light IDS, never colors (on PC the colors live in carcols) —
// so an SD config inherits the fleet table's colors for its
// model, or the alternating fallback below for an unknown model.
// Resolutions are cached per model for the session (the card's
// contents cannot change while the game runs). The persisted
// per-model pick store (DlsPickStore, core.h) is no longer
// consulted — it stays in the save format, unread by DLS.
struct DlsCacheEntry {
    uint32_t model = 0;
    bool done = false;
    int32_t source = 0;
    int32_t sel = 0;  // the effective selection that produced cfg
    DlsCfg cfg;
};
DlsCacheEntry g_dlsCache[8];
void DlsDefaultColors(DlsCfg& cfg) {
    cfg.lightCount = kDlsMaxLights;
    for (int32_t i = 0; i < kDlsMaxLights; ++i)
        cfg.lightRgb[i] = (i % 2 == 0) ? 0xFF0300u : 0x000AFFu;
}
// Read + parse one config file. On success out holds the config
// with the model's fleet colors (or the alternating fallback for
// an unknown model) — the exact treatment the SD path has always
// had.
bool DlsTryFile(const char* fileName, const char* name,
                const DlsFleetModel* fm, DlsCfg& out) {
    size_t bytes = 0;
    if (!scriptReadFile(fileName, g_xmlWork, sizeof(g_xmlWork) - 1,
                        &bytes) ||
        bytes == 0)
        return false;
    DlsCfg parsed;
    if (!ParseDlsText(g_xmlWork, bytes, name, parsed))
        return false;
    if (fm) {
        parsed.lightCount = kDlsMaxLights;
        for (int32_t i = 0; i < kDlsMaxLights; ++i)
            parsed.lightRgb[i] = fm->rgb[i];
    } else {
        DlsDefaultColors(parsed);
    }
    out = parsed;
    return true;
}
const DlsCfg* DlsResolve(uint32_t model, int32_t& sourceOut,
                         int32_t& selOut) {
    for (auto& c : g_dlsCache)
        if (c.done && c.model == model) {
            sourceOut = c.source;
            selOut = c.sel;
            return c.source ? &c.cfg : nullptr;
        }
    const char* name = VehicleModelKey(model);
    if (!name) {
        sourceOut = 0;
        selOut = 0;
        return nullptr;
    }
    DlsCacheEntry* slot = nullptr;
    for (auto& c : g_dlsCache)
        if (!c.done) { slot = &c; break; }
    if (!slot) slot = &g_dlsCache[0]; // full: recycle (31 known models max)
    slot->model = model;
    slot->done = true;
    slot->source = 0;
    slot->sel = 0;
    const DlsFleetModel* fm = DlsFleetFor(name);
    StrBuf fn;
    fn.Add("dls-");
    fn.Add(name);
    fn.Add(".xml");
    if (DlsTryFile(fn.buf, name, fm, slot->cfg)) {
        slot->source = 1;
        slot->sel = 2;
    } else if (fm) {
        BuildEmbeddedDls(*fm, slot->cfg);
        if (slot->cfg.valid) {
            slot->source = 2;
            slot->sel = 1;
        }
    }
    sourceOut = slot->source;
    selOut = slot->sel;
    return slot->source ? &slot->cfg : nullptr;
}

// ----- Phase 4 model helpers ------------------------------------------------------
// The siren legs' demand resolution (format spec §3, mirrored
// from the editor's DlsSirenDemand, with his stock-stage mute
// ruling applied): the explicit mute= leg wins the mute leg;
// the siren= bundle is the mute leg's default source (Off ->
// mute 1) and the ONLY source of the yield demand (Off ->
// yield 0) since the yield= leg's retirement (2026-11-13:
// field, parse and leg resolution removed — the bundle's
// yield half survives as the legacy siren leg's input and
// the runtime's state-line data). A stock stage's mute
// demand is Auto regardless (his settled precedence,
// 2026-11-07 — the manual mute applies on the stock stage;
// its bundle yield demand stays as resolved).
void DlsSirenDemand(const DlsMode* mode, bool stockStage,
                    int32_t& mutePin, int32_t& yieldPin) {
    if (!mode) {
        mutePin = -1;
        yieldPin = -1;
        return;
    }
    mutePin = mode->muteLeg >= 0 ? mode->muteLeg
              : mode->siren ? 1 : -1;
    yieldPin = mode->siren ? 0 : -1;
    if (stockStage) mutePin = -1;
}
// The stage a fresh instance starts at: OFF for a declared
// config (Phase 4 — a car starts OFF at boot, on vehicle entry
// and at duty start), the legacy default stage otherwise.
int32_t DlsInitialStage(const DlsCfg* cfg) {
    return (cfg && cfg->hasDecl) ? kDlsStageOff : kDlsStageDefault;
}

// ----- DLS memory backend (the real DLS mechanism) ----------------------------
// Ported from the Route B probe line (routeb-diff/src72), where every
// piece below was hardware-proven across runs 3-10; the governing
// contract is DLS-MEMORY.md §6 (gate 4 of 4, closed by run 10):
//
//   * At boot the plugin re-scans process memory for the game's
//     global siren-settings table: blocks of 21 records x 0x48
//     (1 header record + 20 EmergencyLight records) at 0x5E8 pitch,
//     ascending sirenSettings id. One found block addresses every
//     id: block(id) = found + (id - foundId) x 0x5E8. The binding is
//     an INDEX, not a pointer — which is why the table is found by
//     scanning, never by following the vehicle.
//   * Before the first write to an id, its block is verified (header
//     count 20 / header id / all 20 colors byte-exact vs the
//     embedded carcols table) and snapshotted in-plugin. The header
//     word at +0x2C (kDmRateOff) is a per-setting sequencer rate,
//     not an identity field, and is never part of the gate.
//   * A stage application writes FlashSeq words in place (record =
//     block + 0x48 + light x 0x48, FlashSeq at +0x20). The sequencer
//     reads the table LIVE per beat (run 10), so adoption is NONE:
//     the engine never touches the vehicle's siren state to make a
//     pattern land. Restore = write the snapshot back.
//   * apply_default_siren_settings stages are expressed as the PC
//     meaning: the id's block is restored to stock and the engine
//     writes nothing for that id while the stage is active.
//
// Safety invariants (probe discipline, non-negotiable): every read
// and write is svcQueryMemory-validated; no write before that id's
// verify + snapshot; never write outside a verified block's 0x5E8;
// the engine fails dark (no writes, DLS page reports unavailable) if
// the table is not found or verification fails. One id is
// player-active at a time; a write is global to the setting id
// (setting 13 covers police + sheriff, setting 1 five models, AI
// included) for as long as it stands — a scope property of the
// table, carried as a design constraint, not a defect.
//
// Lifecycle: DlsMemTick() advances the locate in slices from the
// main loop (one merged memory-map walk — base search + region
// collect in a single pass — then dispositions, a scan-order bias,
// and the chunked scan), time-boxed per tick so no other subsystem
// waits on it; DLS stays dark until the table is located +
// verified. The scan stops at the first candidate that proves the
// whole fleet table inline (the optimized locate, DLS-MEMORY.md
// §7); a candidate that fails that proof is skipped and the scan
// resumes, so the worst case is the full scan the probe shipped.
// All doc-derived constants below are the probe's own
// (fingerprint-base-relative where applicable — see the
// two-base-conventions note in DLS-MEMORY.md §5o).

