// LSPDNX — one NRO, API-first. Phase 1: Core/Duty complete. Phase 2: DLS lighting
// (real DLS: stage patterns written into the game's own siren-settings
// table in memory; see the Phase 2 section) + LSPDFR-style garages.
// Phase 4: the LSPDFR duty flow replaces the menu duty/garage —
// locker-room duty points, the Police Locker (the restored
// original uniform selection), and a vehicle selection scene
// at the garage (PHASE4-DUTYFLOW.md).
// From-scratch rewrite on the LSPDFR 0.4.9 decompilation's architecture:
// core state + custom-native API + stored personas + data tables +
// locker-room duty with a civilian character snapshot, station /
// agency / loadout selection, and context menus.
// Spec: goals/build-lspdfr-nx-for-switch/files/LSPDNX-FOUNDATION-SPEC.md
//
// Based on ScriptHookV-NX by MEGATARD (@Geekmaxver).
// Original source: https://github.com/Geekmaxxer/ScriptHookV-NX

// Split note (docs/MAIN-CPP-SPLIT-PLAN.md): this file is the
// former main.cpp, renamed to core.cpp at the end of the split.
// It holds the core state, the snapshot/stores layer, the native
// probes, the welcome screen, Run() and the plugin descriptor;
// every subsystem lives in its own unit behind core.h.

#include "script.h"
#include "shv/settings.h"
#include "api.h"
#include "data_tables.h"
// loadout_tables.h carries a static this TU does not use
// (kAgencyShort, since the duty extraction); -Werror is uniform
// across units, so silence that one diagnostic for this include.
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
#include "bridge_tables.h"
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "selftest.h"
#include "custody.h"
#include "duty.h"
#include "doorlock.h"
#include "dls_mem.h"
#include "btnicons.h"


// Phone controls (PAD ids): D-pad Up doubles as the phone button, so the
// LB + Up menu combo must suppress these while LB is held (see Run()).
// The cellphone set is the D-pad's group-0 alias family: during gameplay
// the pad surfaces as these ids, not the frontend ones (commands_pad.sch).
                  // press) — dev_ng commands_pad.sch; the audit
                  // input census (AUDIT-P2 section 4) reads it
                  // nowhere: the Police Locker's Face Camera key.



// Relationship groups (joaat of the group name), per LSPDFR's duty flow:
// officers treat an on-duty player as a cop; off duty restores PLAYER.

// CR-03 TEST SWITCH (2026-10-19, discriminator build ONLY —
// not production): when true, ToolsTick skips the per-frame
// ToolsDrawRadarReadout / ToolsDrawAlpr draws while every
// other Tools path (poll, sweep, scan, locks, dedupe,
// housekeeping, feed, beeps, blips) runs identically. This
// isolates the pre-audit's S-1 hypothesis (docs/
// CR3-RADAR-PREAUDIT.md): the Tools draws are the only mod
// activity feeding the game's render pipeline that exists
// exclusively in the radar/ALPR ON state. Production
// (6d68b6f9) has this false; restoring production = set it
// false and rebuild. Declared early because both the Tools
// draw gate and the stations.txt tools-line stamp read it.


// ---------- core state (POD only: no global constructors allowed) ----------


bool g_welcomeGate = false;

CoreState g_core;

void PushEvent(int32_t type, int32_t a, int32_t b) {
    const uint32_t slot = g_core.evTotal % 32;
    g_core.evType[slot] = type;
    g_core.evA[slot] = a;
    g_core.evB[slot] = b;
    g_core.evTotal += 1;
    g_core.evHead = g_core.evTotal;
}
PersonaRec* FindPersona(int32_t ped) {
    for (auto& p : g_core.personas)
        if (p.used && p.ped == ped) return &p;
    return nullptr;
}
// G-06/07 Gate D (2026-10-28 gameplay audit): the pure half of
// lazy reclamation — pick the slot PersonaEnsureSlot may
// re-issue when the pool is full. Pass 1 prefers a slot that
// was reserved but never generated (!ready); pass 2 takes any
// remaining eligible slot. A slot is eligible only when it is
// used and its recorded ped no longer exists; a slot whose ped
// still exists is never taken, and with no eligible slot the
// pick is -1. The arrays are the caller's snapshot of the
// pool — the
// function reads nothing else, so the boot self-test can drive
// the whole preference matrix directly.
int32_t PersonaReclaimPick(const bool used[16], const bool ready[16],
                           const bool exists[16]) {
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 16; ++i) {
            if (!used[i] || exists[i]) continue;
            if ((pass == 0) == ready[i]) continue;
            return i;
        }
    }
    return -1;
}
// Reserve-or-find the persona record for a ped: the persona
// store's one create path. The PERSONA_ENSURE handler is a thin
// wrapper over this; the traffic stop links its driver through
// here too (section 16). Returns the record slot, or -1 when the
// ped is null, the entity does not exist, or the 16-record pool
// is full and no dead slot can be reclaimed (Gate D). The
// record is only
// RESERVED here — generation is deferred to the core tick
// (GeneratePersona fills the fields and fires EV_PERSONA_CREATED).
int32_t PersonaEnsureSlot(int32_t ped) {
    if (!ped) return -1;
    if (PersonaRec* p = FindPersona(ped))
        return int32_t(p - g_core.personas);
    // G-06/07 Gate A (2026-10-28 gameplay audit): never RESERVE a
    // slot for a handle whose entity does not exist — the core
    // tick's generation pass tests existence too, so such a
    // reservation could never generate and would leak the slot
    // for the whole session. Existing records (the FindPersona
    // hit above) are unaffected; only new reservations refuse.
    if (!ENTITY::DOES_ENTITY_EXIST(Ped(ped))) return -1;
    for (int i = 0; i < 16; ++i) {
        if (!g_core.personas[i].used) {
            g_core.personas[i] = PersonaRec{};
            g_core.personas[i].used = true;
            g_core.personas[i].ped = ped; // generation deferred to core tick
            return i;
        }
    }
    // G-06/07 Gate D: the pool is full — lazily reclaim a slot
    // whose recorded ped no longer exists (PersonaReclaimPick
    // prefers a never-generated one). The reclaimed slot is
    // reset with the same whole-struct assignment the fresh
    // reservation above uses, before the reservation writes
    // run, so no field of the old identity survives. Gate A's
    // refusal above still governs: reclaim never fires to
    // serve a ped that does not exist, and a slot whose ped
    // still exists is never taken.
    {
        bool rkUsed[16], rkReady[16], rkExists[16];
        for (int i = 0; i < 16; ++i) {
            rkUsed[i] = g_core.personas[i].used;
            rkReady[i] = g_core.personas[i].ready;
            rkExists[i] =
                ENTITY::DOES_ENTITY_EXIST(Ped(g_core.personas[i].ped));
        }
        const int32_t pick = PersonaReclaimPick(rkUsed, rkReady, rkExists);
        if (pick >= 0) {
            g_core.personas[pick] = PersonaRec{};
            g_core.personas[pick].used = true;
            g_core.personas[pick].ped = ped; // generation deferred, as above
            return pick;
        }
    }
    return -1;
}

// ---------- civilian character snapshot ------------------------------------
// Captured BEFORE the duty loadout is applied, persisted to its own
// journaled record pair (civ-a.bin / civ-b.bin), restored exactly on
// go-off-duty, and used for boot recovery after an interrupted shift.


CivSnapshot g_civ;

// Word layout: 0 model, 1 health, 2 armour, 3 maxHealth,
// 4..39 components (12 x 3), 40..55 props (8 x 2), 56 weapon count,
// 57..120 weapons (32 x hash, ammo), 121 faceToken (the first
// spare word — EUP Stage 2; pre-Stage-2 records carry 0 there,
// which parses as no face), 122..127 spare zero. The record
// stays 128 words and the CivStore schema stays 1.
void SerializeSnapshot(const CivSnapshot& s, uint32_t (&w)[kSnapWords]) {
    for (int i = 0; i < kSnapWords; ++i) w[i] = 0;
    w[0] = s.model;
    w[1] = uint32_t(s.health);
    w[2] = uint32_t(s.armour);
    w[3] = uint32_t(s.maxHealth);
    w[121] = s.faceToken;
    for (int c = 0; c < kSnapComps; ++c)
        for (int k = 0; k < 3; ++k) w[4 + c * 3 + k] = uint32_t(s.comp[c][k]);
    for (int a = 0; a < kSnapProps; ++a)
        for (int k = 0; k < 2; ++k) w[40 + a * 2 + k] = uint32_t(s.prop[a][k]);
    w[56] = uint32_t(s.weaponCount);
    for (int i = 0; i < s.weaponCount && i < kSnapWeapons; ++i) {
        w[57 + i * 2] = s.weaponHash[i];
        w[58 + i * 2] = uint32_t(s.weaponAmmo[i]);
    }
}
void ParseSnapshot(const uint32_t (&w)[kSnapWords], CivSnapshot& s) {
    s = CivSnapshot{};
    s.model = w[0];
    s.valid = s.model != 0;
    s.health = int32_t(w[1]);
    s.armour = int32_t(w[2]);
    s.maxHealth = int32_t(w[3]);
    for (int c = 0; c < kSnapComps; ++c)
        for (int k = 0; k < 3; ++k) s.comp[c][k] = int32_t(w[4 + c * 3 + k]);
    for (int a = 0; a < kSnapProps; ++a)
        for (int k = 0; k < 2; ++k) s.prop[a][k] = int32_t(w[40 + a * 2 + k]);
    s.weaponCount = int32_t(w[56]);
    if (s.weaponCount < 0) s.weaponCount = 0;
    if (s.weaponCount > kSnapWeapons) s.weaponCount = kSnapWeapons;
    for (int i = 0; i < s.weaponCount; ++i) {
        s.weaponHash[i] = w[57 + i * 2];
        s.weaponAmmo[i] = int32_t(w[58 + i * 2]);
    }
    s.faceToken = w[121];
}
// ---------- persistence ------------------------------------------------------
// Two journaled SavedSettings records. Both objects live as stack locals
// in Run(); the tick reaches them through these pointers (POD globals).

// The journaled stores' format tags (K-03 pin, 2026-10-20): one
// named constant per SavedSettings record, in LXP order — the
// boot self-test pins every one of them (StoreTagsSelfTest), so
// a tag slip that would orphan every existing save fails the
// boot test instead of silently starting fresh. "LXP1".."LXP9"
// are the ASCII tags 0x4C585031..39; LXP10..LXP13 continue the
// last byte in hex (0x41..44 = "LXPA".."LXPD"). RECCAP
// (2026-11-16): the persons/docket stores left the LXP
// sequence — each is a chunk chain whose tags run
// base..base+chunks-1 (persons 0x60..68 over kRecStoreChunks;
// docket 0x70..7A over kRecCaseChunks — the docket chain
// grew to 11 with CFIX-SCHED), clear of every LXP tag; the
// pin covers both bases and both chain tops, so a
// chunk-count change that reached another store's tags
// fails here too. The retired LXP7/LXP8 tags stay
// unassigned on purpose: nothing may ever read them again.
constexpr uint32_t kStoreTagDuty = 0x4C585031u;     // LXP1
constexpr uint32_t kStoreTagChar = 0x4C585045u;     // LXP14
bool StoreTagsSelfTest() {
    return kStoreTagDuty == 0x4C585031u &&
           kStoreTagCiv == 0x4C585032u &&
           kStoreTagDlsPick == 0x4C585033u &&
           kStoreTagCp == 0x4C585034u && kStoreTagOutfit == 0x4C585035u &&
           kStoreTagTm == 0x4C585036u &&
           kStoreTagPersonsBase == 0x4C585060u &&
           kStoreTagPersonsBase + kRecStoreChunks - 1 == 0x4C585068u &&
           kStoreTagDocketBase == 0x4C585070u &&
           kStoreTagDocketBase + kRecCaseChunks - 1 == 0x4C58507Au &&
           kStoreTagTools == 0x4C585039u &&
           kStoreTagCallouts == 0x4C585041u &&
           kStoreTagBackup == 0x4C585042u &&
           kStoreTagPursuit == 0x4C585043u &&
           kStoreTagLastDuty == 0x4C585044u &&
           kStoreTagChar == 0x4C585045u &&
           kStoreTagFace == 0x4C585046u;
}

// The duty-store word parse, factored out of DutyStore::Load so
// the boot self-test can exercise it against crafted words (the
// store itself reads through SavedSettings from the SD journal;
// the test must never write crafted records over the player's
// real settings). Pure: words in, selection out, no state read
// but the const loadout table.
//
// The range checks compare the UNSIGNED words, before any
// signed conversion (audit P2, 2026-10-27): the previous form
// cast first — int32_t(w) < N — so a high-bit word cast negative,
// passed the one-sided check, and stored negative; with
// agencyExplicit set, a negative selAgency was then copied into
// agency, and the loadout correction below (and later consumers)
// indexed kAgencyLoadouts / kStations with it. Out-of-range
// words fall back to the same defaults as before.
DutyParsed ParseDutyWords(const uint32_t (&w)[8]) {
    DutyParsed d;
    d.onDuty = w[0] != 0;
    d.agency = w[1] < 16u ? int32_t(w[1]) : 0;
    d.station = w[2] < 11u ? int32_t(w[2]) : 4;
    d.evTotal = w[3];
    d.agencyExplicit = w[4] != 0;
    d.selAgency = w[5] < 16u ? int32_t(w[5]) : 0;
    if (d.agencyExplicit) d.agency = d.selAgency;
    d.loadoutIdx = int32_t(w[6]);
    if (d.loadoutIdx < 0 ||
        d.loadoutIdx >= kAgencyLoadouts[d.agency].count)
        d.loadoutIdx = 0;
    d.snapshotState = w[7] <= 2u ? int32_t(w[7]) : 0;
    return d;
}

struct DutyStore {
    ScriptHook::Util::SavedSettings<8> store;
    // Schema 2 (phase 1): phase-0 records (4 words, schema 1) fail the
    // count check and are ignored once — duty state starts fresh.
    DutyStore() : store(kStoreTagDuty, 2, "state-a.bin", "state-b.bin") {}
    void Load() {
        uint32_t w[8]{};
        if (!store.Load(w)) return;
        const DutyParsed d = ParseDutyWords(w);
        g_core.onDuty = d.onDuty;
        g_core.agency = d.agency;
        g_core.station = d.station;
        g_core.evTotal = d.evTotal;
        g_core.agencyExplicit = d.agencyExplicit;
        g_core.selAgency = d.selAgency;
        g_core.loadoutIdx = d.loadoutIdx;
        g_core.snapshotState = d.snapshotState;
    }
    void Save() {
        const uint32_t w[8] = {g_core.onDuty ? 1u : 0u, uint32_t(g_core.agency),
                               uint32_t(g_core.station), g_core.evTotal,
                               g_core.agencyExplicit ? 1u : 0u,
                               uint32_t(g_core.selAgency),
                               uint32_t(g_core.loadoutIdx),
                               uint32_t(g_core.snapshotState)};
        if (store.Save(w)) g_core.dirty = false;
    }
};

// H-02 (2026-10-20): a CivStore::Invalidate write that fails
// twice (the attempt + one immediate retry) is surfaced through
// stations.txt: Invalidate bumps this counter and flags the
// station log dirty (its definition lives with the station-log
// section far below; the extern declaration is what lets this
// early store reach it), and SaveStationLog prints the count.
extern bool g_stationLogDirty;
// The station log's immediate save (defined with SaveStationLog
// below): session boundaries (duty transitions, DLS detach) call
// it so their lines are durable in stations.txt at once, without
// waiting for the Run() loop's throttled drain.
void StationLogFlush();
int32_t g_civInvalidateFailures = 0;

DutyStore* g_dutyStore = nullptr;
CivStore* g_civStore = nullptr;

// Float <-> word bit-cast for the persisted blend mixes (the
// FaceStore stores FLOAT fields as their exact bit patterns
// in uint32_t words (the parked CharStore skin section did
// the same — src/parked/eup_parked.h).

// ---------- civilian face store (LXP15, EUP Stage 2) -------------------------
// The freemode civilian's face, captured alongside every
// civilian snapshot (CaptureFace, in the duty section) and
// paired to it by token: the CivSnapshot record carries the
// same token at its word 121, and a restore applies this
// record only when the tokens match, the record is present
// and the restored model is a freemode hash — story-model
// civilians never carry a face (present=0, token still
// paired, so the pair stays atomic). Journaled like the
// other stores (tag 0x4C585046 = "LXP15", files face-a.bin /
// face-b.bin, SavedSettings<48>, schema 1).
// Layout (48 words): w0 token, w1 present (0/1), w2..w7
// blend heads/tex (6 int32), w8..w10 blend mixes (float
// bit-cast), w11 isParent, w12 eyeColour, w13..w25 overlay
// values (the raw GET_PED_HEAD_OVERLAY ints, one word per
// slot 0..12), w26..47 spare zero.
// KNOWN LIMITATION (dev_ng / SDK, this build): overlay
// opacity/tint and hair tint have NO getters —
// GET_PED_HAIR_TINT (0xa17f1e4c38feda3f) is registered:false
// in the host native-index and no overlay-opacity/tint
// getter exists at all — so the capture takes blend +
// overlay VALUES + eye colour exactly; a restore applies
// overlays at opacity 1.0 and writes no tints.
FaceStore* g_faceStore = nullptr;

// Per-model DLS config picks (Config cycling on the DLS page,
// 2026-10-18): model hash -> selection code — 0 = never cycled (the
// default resolution decides), 1 = Embedded, 2 = SD slot 1 (the
// model's own lspdnx-dls-<model>.xml), 3..12 = Extra 1..10 (the
// universal lspdnx-dls-extra*.xml, force-bound to the model),
// 13..22 = Livelights 1..10 (the model's own
// lspdnx-Livelights-<model>*.xml, force-bound to the model).
// Journaled like the duty stores; DlsResolve consults it for every
// model, so the attach path and the DLS page
// agree on which config is "the" config for a model. Instantiated
// as a stack local in Run() alongside the other stores.
DlsPickStore* g_dlsPickStore = nullptr;

// ---------- Custom Pullover behaviour store --------------------------------
// The Custom Pullover layer's persisted knobs (PHASE3-PULLOVER.md
// section 12): follow distance, follow style, mimic side, hold-horn
// reposition destination. Same journal family as the stores above
// (tag 0x4C585034 = "LXP4", files lspdnx-cp-a.bin / lspdnx-cp-b.bin
// under settings/); word layout: w[0] follow distance index
// (0 = 8 m, 1 = 12 m, 2 = 18 m), w[1] follow style (0 Cautious,
// 1 Normal, 2 Assertive), w[2] mimic side (0 Right, 1 Left),
// w[3] reposition (0 New Spot, 1 Behind Me). Defaults are the
// original the original LSPDNX's own values, so an untouched install
// behaves exactly like the original. Every knob wires to a real
// branch in the pullover machinery — see the section 12 table.
CpStore* g_cpStore = nullptr;

// ---------- Outfit store (Phase 4) — DORMANT since 2026-10-19 -----------------
// The freemode outfit catalog was REMOVED from the shipped build
// (StarkillerVv, 2026-10-19: the entries are authored for EUP /
// DLC-era wardrobe components that do not exist in the port's
// base data; the catalog is parked in src/parked/
// outfits_parked.h, generated alongside the live tables). This
// store stays exactly as shipped — same tag, same files, same
// layout — so a future return of the outfits keeps old saves
// valid; NOTHING reads or applies its picks anymore. Load still
// validates entry indices against the PARKED catalog's count.
// The duty flow's Character picks — one outfit entry plus its
// component-toggle overrides per agency — journaled like the
// other stores (tag 0x4C585035 = "LXP5", files lspdnx-outfit-a.bin /
// lspdnx-outfit-b.bin). SavedSettings caps at 256 words, so the
// layout is 16 words per agency: w0 = the entry index + 1 (0 = no
// pick, i.e. the loadout's default variation), w1..w12 = one
// packed toggle record each — (slotEnc << 16) | (drawable << 8)
// | texture, with 0xFFFFFFFF marking an empty record; slotEnc =
// kind * 32 + slot (kind 0 = component, 1 = prop). Drawable /
// texture bytes cover the XML's ranges with room (0..255; a
// record outside is dropped at load). The layout is frozen: a
// future return of the outfits reads these files unchanged.
// The 2026-10-19 restore of the outfit selection (StarkillerVv)
// brought back the ORIGINAL LSPDNX (original-era) selection —
// NOT this catalog — and the original persisted nothing, so
// this store stays dormant exactly as shipped (PHASE4-
// DUTYFLOW.md §2.3).
// The parked catalog's entry count (src/parked/
// outfits_parked.h): the dormant store's validation bound.

OutfitStore* g_outfitStore = nullptr;

// ---------- uniform selection (the original LSPDNX, restored 2026-10-19) -----
// The original-era build's outfit selection (StarkillerVv's
// correction, 2026-10-19 17:01: "No.. not lspdfr, lspdnx"),
// recovered from the final original tree
// (~/workspace/lspdfr-nx/upstream/source, = reference/
// last-sc-build) and converted by tools/gen_uniform_tables.py
// into src/uniform_tables.h. PHASE4-DUTYFLOW.md §2.3 carries
// the full recovery record (§2.3). In the original:
//   * the Duty tab's "Duty Uniform" row opened a character
//     creator (duty.sc LSPDNX_CHAR_*): agency x gender picked
//     one of 9 uniform ped models (the LSPDNX_UNIFORM_MODEL
//     picker), and seven sliders dressed it — Top (JBIB),
//     Head, Arms, Accessories, Gear, Insignia, Props — each
//     clamped/wrapped against the model's LIVE drawable
//     counts, textures 0, palette 0; -1 = None on the last
//     four (apply skips a negative component, CLEARS a
//     negative prop).
//   * the duty path itself applied ONE variation: the JBIB
//     drawable (LSPDNX_APPLY_UNIFORM_VARIANT) on the frame
//     after the model swap, clamped the same way.
//   * NOTHING persisted: the whole selection was session
//     globals (g_char_* / g_lspdnx_uniform_*). So the SELECTION
//     is here: session state only, and the LXP5 store stays
//     dormant. (The one deliberate extension past the
//     original, StarkillerVv 2026-10-19: the locker's Last
//     Duty Outfit row persists the WORN look in its own LXP13
//     record — see LastDutyStore below.)
// In the locker the selection is rows (see the locker hooks):
// Outfit = the uniform model (Default = no override, the
// shipped character flow), then the seven sliders in the
// creator's own order after Top. The state below mirrors the
// original's globals one for one (defaults from globals.sc).
CharLookState g_charLook;

// The model's live drawable count for one slot (the count
// natives the duty probe set verifies; called only from the
// locker/duty dress paths, never per frame).
int32_t CharSlotLiveCount(Ped ped, int32_t s) {
    const CharSlotDef& sd = kCharSlots[s];
    if (sd.kind == 0)
        return PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, sd.id);
    return PED::GET_NUMBER_OF_PED_PROP_DRAWABLE_VARIATIONS(ped, sd.id);
}

// LSPDNX_CHAR_APPLY's per-slot rule, verbatim: the count is
// floored at 1 and an out-of-range value resets to 0 (the
// state itself is corrected, as the original corrected its
// globals); a negative None-slot component is skipped, a
// negative prop is cleared, and a prop on a model with no
// prop drawables becomes None outright.
void CharApplySlot(Ped ped, int32_t s) {
    const CharSlotDef& sd = kCharSlots[s];
    int32_t v = g_charLook.v[s];
    if (sd.kind == 1) {
        if (v < 0) {
            PED::CLEAR_PED_PROP(ped, sd.id);
            return;
        }
        int32_t n = PED::GET_NUMBER_OF_PED_PROP_DRAWABLE_VARIATIONS(
            ped, sd.id);
        if (n < 1) {
            g_charLook.v[s] = -1;
            PED::CLEAR_PED_PROP(ped, sd.id);
            return;
        }
        if (v >= n) {
            v = 0;
            g_charLook.v[s] = 0;
        }
        PED::SET_PED_PROP_INDEX(ped, sd.id, v, 0, false);
        return;
    }
    if (v < 0 && sd.allowNone) return;
    int32_t n = PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, sd.id);
    if (n < 1) n = 1;
    if (v >= n) {
        v = 0;
        g_charLook.v[s] = 0;
    }
    if (v < 0) v = 0;
    PED::SET_PED_COMPONENT_VARIATION(ped, sd.id, v, 0, 0);
}

// The dress rule, locker preview and duty-on alike: the Top
// (JBIB) variation always applies — it is the original duty
// path's own variation (LSPDNX_APPLY_UNIFORM_VARIANT). The
// creator's other sliders apply once the selection has been
// touched: in the original, any creator nudge applied the
// whole slider set to the ped he was wearing, and nothing
// ever un-applied it within the session.
void ApplyCharLook(Ped ped) {
    if (!ped) return;
    CharApplySlot(ped, 0);
    if (!g_charLook.touched) return;
    for (int32_t s = 1; s < kCharSlotCount; ++s) CharApplySlot(ped, s);
}
// ---------- last duty outfit (LXP13, StarkillerVv 2026-10-19) -----------------
// The locker's "Last Duty Outfit" row: one press re-wears the
// look the player actually wore on his previous shift — the
// uniform index + the full slider set + the touched state,
// exactly the CharLookState the shift started with. The look
// is captured at every shift start (FinishDutyOn calls
// LastDutyCapture), so it survives a reboot and the row works
// on the first locker visit of a new session.
// The store is a NEW journaled slot, LXP13 (tag 0x4C585044 =
// "LXPD", files lastduty-a.bin / lastduty-b.bin) — NOT the
// dormant LXP5: that store's layout is frozen by its own
// header contract so a future return of the parked outfit
// catalog reads its files unchanged, and its 256 words are
// fully owned by the per-agency picks besides. A separate
// small record keeps both promises.
// Layout (16 words): w0 = present (0/1), w1 = uniform + 1
// (0 = the Default look), w2..w8 = the seven slider values
// + 1 each (kCharSlots order; the +1 bias keeps -1 "None"
// representable in an unsigned word), w9 = touched (0/1),
// w10..15 = 0. Load validates every field and drops the
// whole record on any violation (no half-trusted look).
LastDutyStore* g_lastDutyStore = nullptr;

// The worn look, captured as a shift starts: the record is
// exactly the selection state FinishDutyOn just dressed the
// player in. Applying the stored look in the locker and
// Confirming re-saves the same values here — idempotent.
void LastDutyCapture() {
    if (!g_lastDutyStore) return;
    g_lastDutyStore->present = true;
    g_lastDutyStore->uniform = g_charLook.uniform;
    for (int32_t s = 0; s < kCharSlotCount; ++s)
        g_lastDutyStore->v[s] = g_charLook.v[s];
    g_lastDutyStore->touched = g_charLook.touched;
    g_lastDutyStore->Save();
}

// Behaviour accessors (defaults = the original's values while the
// store is not up).
int32_t CpFollowDistIdx() {
    if (!g_cpStore) return 1;
    const int32_t v = g_cpStore->followDistIdx;
    return v < 0 ? 0 : v > 2 ? 2 : v;
}
int32_t CpFollowDistValue() {
    const int32_t i = CpFollowDistIdx();
    return i == 0 ? 8 : i == 2 ? 18 : 12;
}
int32_t CpFollowStyleIdx() {
    if (!g_cpStore) return 1;
    const int32_t v = g_cpStore->followStyle;
    return v < 0 ? 0 : v > 2 ? 2 : v;
}
const char* CpFollowStyleName() {
    const int32_t i = CpFollowStyleIdx();
    return i == 0 ? "Cautious" : i == 2 ? "Assertive" : "Normal";
}
// Follow style -> (cruise speed, DRIVINGMODE). Every value is
// sourced (PHASE3-PULLOVER.md section 12): Normal is the original's
// own follow call (18.0 + DRIVINGMODE_AVOIDCARS 786469); Cautious
// slows to the original's own pull-over drive speed (12.0) on
// DRIVINGMODE_STOPFORCARS (786603 — dev_ng: stops for cars and
// peds, obeys lights); Assertive takes the original's flee speed
// (30.0) on DRIVINGMODE_AVOIDCARS_RECKLESS (786468 — the AVOIDCARS
// flag set without DF_StopForCars).
void CpFollowStyleParams(float& speed, int32_t& mode) {
    switch (CpFollowStyleIdx()) {
        case 0: speed = 12.0f; mode = 786603; return;
        case 2: speed = 30.0f; mode = 786468; return;
        default: speed = 18.0f; mode = 786469; return;
    }
}
bool CpMimicLeft() { return g_cpStore && g_cpStore->mimicSide == 1; }
bool CpReposBehind() { return g_cpStore && g_cpStore->reposition == 1; }

// ---------- custom native handlers (thin: state only, no natives/IO) -------

struct Ctx {
    uint64_t* result;
    uint32_t count, pad;
    uint64_t* args;
};
void SetRes(Ctx& c, uint64_t v) { *c.result = v; }

void H_ApiVersion(void* raw) { SetRes(*static_cast<Ctx*>(raw), 1); }
void H_IsOnDuty(void* raw) { SetRes(*static_cast<Ctx*>(raw), g_core.onDuty ? 1 : 0); }
void H_SetDuty(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    if (c.count >= 1) g_core.pendingDuty = c.args[0] ? 1 : 0;
    SetRes(c, 1);
}
void H_GetAgency(void* raw) { SetRes(*static_cast<Ctx*>(raw), uint64_t(g_core.agency)); }
void H_GetStation(void* raw) { SetRes(*static_cast<Ctx*>(raw), uint64_t(g_core.station)); }
void H_SetAgency(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, 0);
    if (c.count < 1) return;
    const int32_t a = int32_t(c.args[0]);
    if (a < 0 || a >= 16) return;
    g_core.pendingAgency = a; // applied by the core tick (off duty only)
    SetRes(c, 1);
}
void H_GetLoadout(void* raw) { SetRes(*static_cast<Ctx*>(raw), uint64_t(g_core.loadoutIdx)); }
void H_GetSnapshotState(void* raw) {
    SetRes(*static_cast<Ctx*>(raw), uint64_t(g_core.snapshotState));
}
void H_PersonaEnsure(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, uint64_t(int64_t(-1)));
    if (c.count < 1) return;
    const int32_t slot = PersonaEnsureSlot(int32_t(c.args[0]));
    if (slot >= 0) SetRes(c, uint64_t(slot));
}
int32_t PersonaFieldGet(const PersonaRec& p, int32_t f) {
    switch (f) {
        case LxApi::PF_READY: return p.ready ? 1 : 0;
        case LxApi::PF_LICENSE: return p.license;
        case LxApi::PF_WANTED: return p.wanted;
        case LxApi::PF_CITATIONS: return p.citations;
        case LxApi::PF_TIMES_STOPPED: return p.timesStopped;
        case LxApi::PF_IDENTIFIED: return p.identified;
        case LxApi::PF_GENDER: return p.gender;
        case LxApi::PF_FIRST_IDX: return p.firstIdx;
        case LxApi::PF_LAST_IDX: return p.lastIdx;
        case LxApi::PF_CONTRABAND: return int32_t(p.contraband);
        case LxApi::PF_PULLABLE: return p.pullable ? 1 : 0;
        default: return -1;
    }
}
void H_PersonaGet(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, uint64_t(int64_t(-1)));
    if (c.count < 2) return;
    PersonaRec* p = FindPersona(int32_t(c.args[0]));
    if (p) SetRes(c, uint64_t(int64_t(PersonaFieldGet(*p, int32_t(c.args[1])))));
}
void H_PersonaSet(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, 0);
    if (c.count < 3) return;
    PersonaRec* p = FindPersona(int32_t(c.args[0]));
    if (!p || !p->ready) return;
    const int32_t f = int32_t(c.args[1]), v = int32_t(c.args[2]);
    // One field per call, validated BEFORE assignment (audit P2,
    // 2026-10-27; ranges documented in api.h): an out-of-range
    // value rejects the call — the result stays 0, the field is
    // untouched, and dirty is not set — the same refusal shape
    // H_SetAgency uses. License is the ELicenseState enum 0..5
    // (5 Revoked included); wanted and identified are 0/1 flags;
    // citations and timesStopped are counters, non-negative with
    // no documented upper bound, so none is enforced. Contraband
    // (bitmask) and pullable (bool coercion) accept every value
    // by construction and stay unvalidated.
    switch (f) {
        case LxApi::PF_LICENSE:
            if (v < 0 || v > 5) return;
            p->license = v;
            break;
        case LxApi::PF_WANTED:
            if (v != 0 && v != 1) return;
            p->wanted = v;
            break;
        case LxApi::PF_CITATIONS:
            if (v < 0) return;
            p->citations = v;
            break;
        case LxApi::PF_TIMES_STOPPED:
            if (v < 0) return;
            p->timesStopped = v;
            break;
        case LxApi::PF_IDENTIFIED:
            if (v != 0 && v != 1) return;
            p->identified = v;
            break;
        case LxApi::PF_CONTRABAND: p->contraband = uint32_t(v); break;
        case LxApi::PF_PULLABLE: p->pullable = v != 0; break;
        default: return;
    }
    g_core.dirty = true;
    SetRes(c, 1);
}
// The pullable opt-out's dedicated setter (API v2, section 16):
// (ped, pullable) -> the PREVIOUS value (0/1), or -1 when the ped
// has no record. Unlike PERSONA_SET it does not require the
// record to be generated (ready): the flag is orthogonal to
// generation — GeneratePersona never touches it — and a consumer
// flagging a suspect must be able to do so in the same breath as
// PERSONA_ENSURE, before the tick generates the record.
void H_PersonaSetPullable(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, uint64_t(int64_t(-1)));
    if (c.count < 2) return;
    PersonaRec* p = FindPersona(int32_t(c.args[0]));
    if (!p) return;
    const int32_t prev = p->pullable ? 1 : 0;
    const bool want = c.args[1] != 0;
    if (p->pullable != want) {
        p->pullable = want;
        g_core.dirty = true;
    }
    SetRes(c, uint64_t(int64_t(prev)));
}
void H_EventCount(void* raw) { SetRes(*static_cast<Ctx*>(raw), g_core.evTotal); }
void H_EventGet(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, 0);
    if (c.count < 2) return;
    const uint32_t idx = uint32_t(c.args[0]);
    if (idx >= g_core.evTotal || g_core.evTotal - idx > 32) return;
    const uint32_t slot = idx % 32;
    const int32_t part = int32_t(c.args[1]);
    const int32_t v = part == LxApi::EP_A ? g_core.evA[slot]
                      : part == LxApi::EP_B ? g_core.evB[slot]
                                            : g_core.evType[slot];
    SetRes(c, uint64_t(int64_t(v)));
}

// ---------- SirenEditor bridge (protocol v1.1) --------------------------
// Provider half of the SirenEditor -> LSPDNX bridge (design
// settled 2026-10-30; SIRENEDITOR-BRIDGE-BRIEF.md; amendment 1
// — SIRENEDITOR-BRIDGE-AMENDMENT-1.md — adds the overwrite
// confirmation + backup below). SirenEditor calls these two
// custom natives to save the config it is editing straight
// into LSPDNX's settings folder, expanded BY SETTING: the text
// lands once per bound model as dls-<model>.xml — the exact
// file DlsResolve reads as that model's SD override. Unlike
// the LxApi handlers above (state only, work queued to the
// tick), SAVE_CONFIG's return contract — the files-written
// count, and -2 for a mid-expansion write failure — can only
// be answered truthfully by writing synchronously, and the
// brief sanctions exactly that: thin handlers, script context,
// no WAIT, no I/O beyond these scriptSaveFile / scriptReadFile
// calls. The save keys off the setting ARGUMENT (the config's
// declared setting), never off any car or preview state.
//
// Amendment 1 (his order: "ask do you want to overwrite if a
// file is already found and add a backup of the old file"):
// before anything is written, every target file of the
// setting is probed; if ANY exists and the caller did not
// confirm (the optional third argument, force), the call
// writes nothing and returns -3 — the ask itself lives in the
// editor, this handler never prompts. On a confirmed
// overwrite, each existing target's old bytes are first
// written verbatim to dls-<model>.xml.bak (one rolling backup
// per model), then the new file replaces it; if a backup
// read or write fails, that file is NOT overwritten and the
// call returns -2.
constexpr size_t kBridgeMaxText = 60u * 1024u; // protocol hard cap

uint64_t BridgeFnv1a64(const char* s) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (; *s; ++s) {
        h ^= uint64_t(uint8_t(*s));
        h *= 0x100000001b3ULL;
    }
    return h;
}
// The setting's bound models, in table order; a count of 0
// means the setting is unknown to the table.
int32_t BridgeModelsFor(int32_t setting, const char* out[], int32_t cap) {
    int32_t n = 0;
    for (int32_t i = 0; i < kBridgeBindingCount; ++i)
        if (kBridgeBindings[i].setting == setting) {
            if (out && n < cap) out[n] = kBridgeBindings[i].model;
            ++n;
        }
    return n;
}
// Protocol verdict for a measured text length: 0 = refuse
// (empty), -1 = refuse (over the 60 KiB hard cap), 1 = proceed.
int32_t BridgeVerdictForLength(size_t len) {
    if (len == 0) return 0;
    if (len > kBridgeMaxText) return -1;
    return 1;
}
// Bounded measure: scans at most cap+1 chars, so an oversize
// text is convicted (returns cap+1) without walking the whole
// caller string.
size_t BridgeMeasureText(const char* text) {
    size_t i = 0;
    while (i <= kBridgeMaxText && text[i]) ++i;
    return i;
}
void BridgeFileName(const char* model, char* out, int32_t cap) {
    int32_t len = 0;
    out[0] = '\0';
    LogCat(out, len, cap, "dls-");
    LogCat(out, len, cap, model);
    LogCat(out, len, cap, ".xml");
}
void BridgeBackupName(const char* model, char* out, int32_t cap) {
    int32_t len = 0;
    out[0] = '\0';
    LogCat(out, len, cap, "dls-");
    LogCat(out, len, cap, model);
    LogCat(out, len, cap, ".xml.bak");
}
// Amendment 1: probe + backup scratch. The SDK file API has
// no stat: scriptReadFile succeeding is exactly "the file
// exists" (the same signal DlsTryFile treats as an SD
// override being present; a zero-byte file reads back as
// success with 0 bytes and counts as existing). The buffer
// mirrors the resolver's own read size (DlsTryFile's
// g_xmlWork convention), so any config the resolver could
// read can be backed up whole. A probe also leaves the
// file's current bytes in this buffer.
char g_bridgeOld[64 * 1024];
bool BridgeProbe(const char* name, size_t& bytesOut) {
    bytesOut = 0;
    return scriptReadFile(name, g_bridgeOld, sizeof(g_bridgeOld) - 1,
                          &bytesOut);
}
// The confirmation decision, pure so the boot battery can pin
// its truth table: a save that would replace at least one
// existing file needs an explicit force; anything else
// proceeds.
bool BridgeNeedsConfirm(bool anyExists, bool force) {
    return anyExists && !force;
}
// One stations-ring line per save call (the brief: on -2 LSPDNX
// logs which model failed; the saved/refused lines give the
// client build its hardware-verification trail).
void BridgeLog(const char* what, int32_t setting, const char* model,
               int32_t files) {
    char line[kStopLogLineCap] = {};
    int32_t len = 0;
    LogCat(line, len, kStopLogLineCap, "bridge save ");
    LogCat(line, len, kStopLogLineCap, what);
    LogCat(line, len, kStopLogLineCap, " setting=");
    LogNum(line, len, kStopLogLineCap, setting);
    if (model) {
        LogCat(line, len, kStopLogLineCap, " model=");
        LogCat(line, len, kStopLogLineCap, model);
    }
    if (files >= 0) {
        LogCat(line, len, kStopLogLineCap, " files=");
        LogNum(line, len, kStopLogLineCap, files);
    }
    StopLogCp(line);
}
int32_t BridgeSaveConfig(int32_t setting, const char* text, bool force) {
    if (!text) {
        BridgeLog("refused (no text)", setting, nullptr, -1);
        return 0;
    }
    const size_t len = BridgeMeasureText(text);
    const int32_t verdict = BridgeVerdictForLength(len);
    if (verdict != 1) {
        BridgeLog(verdict == 0 ? "refused (empty text)"
                               : "refused (text too large)",
                  setting, nullptr, -1);
        return verdict;
    }
    const char* models[kBridgeBindingCount];
    const int32_t count = BridgeModelsFor(setting, models,
                                          kBridgeBindingCount);
    if (count == 0) {
        BridgeLog("refused (unknown setting)", setting, nullptr, -1);
        return 0;
    }
    // Amendment 1: probe EVERY target before anything is
    // written (reads only). The -3 verdict is all-or-nothing
    // across the setting's models: an unconfirmed call that
    // would replace any existing file writes nothing at all.
    char names[kBridgeBindingCount][32];
    bool exists[kBridgeBindingCount];
    bool anyExists = false;
    for (int32_t i = 0; i < count; ++i) {
        BridgeFileName(models[i], names[i], int32_t(sizeof(names[i])));
        size_t oldBytes = 0;
        exists[i] = BridgeProbe(names[i], oldBytes);
        anyExists = anyExists || exists[i];
    }
    if (BridgeNeedsConfirm(anyExists, force)) {
        BridgeLog("refused (exists - confirmation needed)", setting,
                  nullptr, -1);
        return -3;
    }
    for (int32_t i = 0; i < count; ++i) {
        if (exists[i]) {
            // Confirmed overwrite: preserve the old bytes as
            // dls-<model>.xml.bak BEFORE replacing the file.
            // A failed re-read or a failed backup write leaves
            // this file untouched and fails the call with -2
            // on the spot (the protocol's established -2
            // shape: earlier models of the expansion keep
            // their completed backup + overwrite, later ones
            // are untouched, no rollback) — the only copy is
            // never destroyed on a failed backup.
            size_t oldBytes = 0;
            if (!BridgeProbe(names[i], oldBytes)) {
                BridgeLog("FAILED backup-read", setting, models[i], -1);
                return -2;
            }
            char bak[32];
            BridgeBackupName(models[i], bak, int32_t(sizeof(bak)));
            if (!scriptSaveFile(bak, g_bridgeOld, oldBytes)) {
                BridgeLog("FAILED backup", setting, models[i], -1);
                return -2;
            }
        }
        if (!scriptSaveFile(names[i], text, len)) {
            BridgeLog("FAILED", setting, models[i], -1);
            return -2;
        }
    }
    BridgeLog("saved", setting, nullptr, count);
    return count;
}
void H_BridgePing(void* raw) {
    SetRes(*static_cast<Ctx*>(raw), uint64_t(LxApi::BRIDGE_VERSION));
}
void H_BridgeSaveConfig(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, 0);
    if (c.count < 2) return;
    const int32_t setting = int32_t(c.args[0]);
    const char* text = reinterpret_cast<const char*>(c.args[1]);
    // Amendment 1: the optional third argument is the
    // overwrite confirmation (any nonzero value = confirmed);
    // a two-argument call behaves as force = 0.
    const bool force = c.count >= 3 && c.args[2] != 0;
    SetRes(c, uint64_t(int64_t(BridgeSaveConfig(setting, text, force))));
}
// Boot battery for the bridge (pure: no file is written at boot
// — a boot write would clobber the user's real overrides; the
// live PING + refusal paths are counted by the call site in
// selftest.cpp instead). Proves: the api.h literals are the
// FNV-1a-64 of the protocol names; the generated expansion
// table is the CSV's shape (16 bindings, unique models,
// setting 13 -> exactly police + sheriff, setting 1 -> five
// files, unknown settings expand to nothing); the filename
// form; and the text-verdict boundaries (empty / exactly
// 60 KiB / 60 KiB + 1). Amendment 1 adds, still write-free:
// the backup filename form and the confirmation decision's
// truth table. The -3 path itself is NOT exercised at boot:
// convicting it needs a real pre-existing override on the
// card, and a boot-time probe of the user's real targets
// could only assert a card-dependent answer — it is
// hardware-proof only, with the SirenEditor client build.
bool BridgeSelfTest() {
    bool ok = BridgeFnv1a64("LSPDNX_BRIDGE_PING") == LxApi::BRIDGE_PING &&
              BridgeFnv1a64("LSPDNX_BRIDGE_SAVE_CONFIG") ==
                  LxApi::BRIDGE_SAVE_CONFIG &&
              kBridgeBindingCount == 16;
    const char* models[kBridgeBindingCount];
    const int32_t n13 = BridgeModelsFor(13, models, kBridgeBindingCount);
    ok = ok && n13 == 2 && XmlStrEq(models[0], "police") &&
         XmlStrEq(models[1], "sheriff");
    ok = ok && BridgeModelsFor(1, models, kBridgeBindingCount) == 5;
    ok = ok && BridgeModelsFor(0, models, kBridgeBindingCount) == 0 &&
         BridgeModelsFor(3, models, kBridgeBindingCount) == 0 &&
         BridgeModelsFor(9, models, kBridgeBindingCount) == 0 &&
         BridgeModelsFor(99, models, kBridgeBindingCount) == 0 &&
         BridgeModelsFor(-1, models, kBridgeBindingCount) == 0;
    for (int32_t i = 0; i < kBridgeBindingCount && ok; ++i) {
        const BridgeBinding& b = kBridgeBindings[i];
        if (!b.model || !b.model[0]) ok = false;
        if (b.setting != 1 && b.setting != 2 && b.setting != 4 &&
            b.setting != 5 && b.setting != 6 && b.setting != 7 &&
            b.setting != 8 && b.setting != 12 && b.setting != 13)
            ok = false;
        for (int32_t j = i + 1; j < kBridgeBindingCount; ++j)
            if (b.model && kBridgeBindings[j].model &&
                XmlStrEq(b.model, kBridgeBindings[j].model))
                ok = false;
    }
    char name[32];
    BridgeFileName("police", name, int32_t(sizeof(name)));
    ok = ok && XmlStrEq(name, "dls-police.xml");
    ok = ok && BridgeVerdictForLength(0) == 0 &&
         BridgeVerdictForLength(1) == 1 &&
         BridgeVerdictForLength(kBridgeMaxText) == 1 &&
         BridgeVerdictForLength(kBridgeMaxText + 1) == -1 &&
         BridgeMeasureText("") == 0 && BridgeMeasureText("x") == 1;
    // Amendment 1 (pure seams only): the backup filename form
    // and the confirmation decision's truth table — an
    // existing target blocks an unconfirmed save, and nothing
    // else does.
    char bak[32];
    BridgeBackupName("police", bak, int32_t(sizeof(bak)));
    ok = ok && XmlStrEq(bak, "dls-police.xml.bak");
    ok = ok && BridgeNeedsConfirm(true, false) &&
         !BridgeNeedsConfirm(true, true) &&
         !BridgeNeedsConfirm(false, false) &&
         !BridgeNeedsConfirm(false, true);
    return ok;
}

bool Initialize(const ShvNxApi* api) {
    if (!shvBindApi(api)) return false;
    struct {
        uint64_t hash;
        NativeHandler fn;
    } const kNatives[] = {
        {LxApi::API_VERSION, H_ApiVersion},   {LxApi::IS_ON_DUTY, H_IsOnDuty},
        {LxApi::SET_DUTY, H_SetDuty},         {LxApi::GET_AGENCY, H_GetAgency},
        {LxApi::GET_STATION, H_GetStation},   {LxApi::PERSONA_ENSURE, H_PersonaEnsure},
        {LxApi::PERSONA_GET, H_PersonaGet},   {LxApi::PERSONA_SET, H_PersonaSet},
        {LxApi::EVENT_COUNT, H_EventCount},   {LxApi::EVENT_GET, H_EventGet},
        {LxApi::SET_AGENCY, H_SetAgency},     {LxApi::GET_LOADOUT, H_GetLoadout},
        {LxApi::GET_SNAPSHOT_STATE, H_GetSnapshotState},
        {LxApi::PERSONA_SET_PULLABLE, H_PersonaSetPullable},
        {LxApi::BRIDGE_PING, H_BridgePing},
        {LxApi::BRIDGE_SAVE_CONFIG, H_BridgeSaveConfig},
    };
    for (const auto& n : kNatives)
        if (!registerCustomNative(n.hash, n.fn)) return false;
    const uint32_t marker = 1;
    // The marker stays the last write — it proves Initialize ran
    // end-to-end — but its result no longer decides the return
    // (AUDIT-H H-09, 2026-10-20): the file is a 4-byte witness
    // nothing reads, so an SD hiccup must not reject the whole
    // plugin. No logging path exists this early (stations.txt is
    // composed and flushed by the Run() tick, which has not
    // started), so a failed write is silently dropped here.
    (void)scriptSaveFile("initialized.bin", &marker, sizeof(marker));
    return true;
}

// ---------- core tick helpers (game-native context) ----------

bool PlayerReady(Ped& ped) {
    ped = PLAYER::PLAYER_PED_ID();
    return ped && ENTITY::DOES_ENTITY_EXIST(ped) &&
           !ENTITY::IS_ENTITY_DEAD(ped, true);
}
// ---------- the stacking feed queue (FEED-Q, 2026-11-15) ----------
// StarkillerVv's arrival report: at the callout arrive latch the
// "On scene" line and the beat-0 / scene / backup lines land in
// the same seconds and the ticker stacks several boxes over the
// minimap at once. The queue lives INSIDE the stacking Notify
// path — no call site changes its text or call pattern:
//   * every Notify() line enqueues instead of posting;
//   * the Run loop drains the queue (FeedQueueTick): at most
//     ONE post every ~2 seconds, order preserved, nothing lost;
//   * a lone line after a quiet 2 s posts immediately, so
//     single notifications read exactly as before;
//   * the cap is 6 pending: on overflow the OLDEST pending
//     line is dropped and the drop is written to stations.txt
//     — never silent;
//   * the single-instance lines (NotifyStage / NotifyMute /
//     NotifyTone / NotifyDoor below) BYPASS the queue and stay
//     instant — they echo his own button presses and already
//     replace themselves;
//   * the feed-post CARDS (dispatch offer, ID card) are
//     separate BEGIN/END blocks, not Notify lines — untouched.
FeedQueue g_feedQ = {};
void FeedPostRaw(const char* text) {
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, true);
}
void FeedCopyLine(char* dst, const char* src) {
    int32_t i = 0;
    for (; i < FeedQueue::kTextCap - 1 && src[i]; ++i)
        dst[i] = src[i];
    dst[i] = '\0';
}
int32_t FeedQueueOffer(FeedQueue& q, const char* text, int32_t now,
                       char* droppedBuf) {
    if (q.count == 0 &&
        (!q.postedOnce || now - q.lastPostAt > 2000)) {
        // A lone line after a quiet interval: no artificial
        // delay — post it now (the caller does the post).
        q.postedOnce = true;
        q.lastPostAt = now;
        return kFeedPostNow;
    }
    int32_t r = kFeedQueued;
    if (q.count >= FeedQueue::kCap) {
        FeedCopyLine(droppedBuf, q.text[q.head]);
        q.head = (q.head + 1) % FeedQueue::kCap;
        --q.count;
        r = kFeedQueuedDropped;
    }
    FeedCopyLine(q.text[(q.head + q.count) % FeedQueue::kCap],
                 text);
    ++q.count;
    return r;
}
bool FeedQueueTake(FeedQueue& q, int32_t now, char* out) {
    if (q.count == 0) return false;
    if (q.postedOnce && now - q.lastPostAt < 2000) return false;
    FeedCopyLine(out, q.text[q.head]);
    q.head = (q.head + 1) % FeedQueue::kCap;
    --q.count;
    q.postedOnce = true;
    q.lastPostAt = now;
    return true;
}
void Notify(const char* text) {
    if (!text) return;
    char dropped[FeedQueue::kTextCap];
    const int32_t r =
        FeedQueueOffer(g_feedQ, text, MISC::GET_GAME_TIMER(),
                       dropped);
    if (r == kFeedQueuedDropped) {
        char line[320];
        int len = 0;
        line[0] = '\0';
        LogCat(line, len, 320,
               "feed queue overflow - dropped oldest: '");
        LogCat(line, len, 320, dropped);
        LogCat(line, len, 320, "'");
        StopLogCp(line);
    }
    if (r == kFeedPostNow) FeedPostRaw(text);
}
void FeedQueueTick() {
    char buf[FeedQueue::kTextCap];
    if (FeedQueueTake(g_feedQ, MISC::GET_GAME_TIMER(), buf))
        FeedPostRaw(buf);
}
// Door-status feed (DoorLock only): StarkillerVv wants a single door
// line in the ticker — a new status erases the previous one instead
// of stacking under it. END_TEXT_COMMAND_THEFEED_POST_TICKER hands
// back the feed item's handle and THEFEED_REMOVE_ITEM retires it;
// removing a handle whose item already scrolled out of the feed is
// a harmless no-op in the feed system, so the last handle is kept
// and removed blind at the next door post. If the removal native is
// unregistered this degrades to the plain stacking post. Every
// other notification keeps the shared Notify() above.
constexpr uint64_t kHashThefeedRemoveItem = 0x35a0954fc4dc4cadULL;
bool g_doorFeedRemoveProbed = false;
bool g_doorFeedRemoveOk = false;
bool ThefeedRemoveReady() {
    if (!g_doorFeedRemoveProbed) {
        g_doorFeedRemoveProbed = true;
        g_doorFeedRemoveOk = nativeIsAvailable(kHashThefeedRemoveItem);
    }
    return g_doorFeedRemoveOk;
}
int32_t g_doorFeedHandle = 0;
bool g_doorFeedPosted = false;
void NotifyDoor(const char* text) {
    if (g_doorFeedPosted && ThefeedRemoveReady())
        HUD::THEFEED_REMOVE_ITEM(g_doorFeedHandle);
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    g_doorFeedHandle =
        HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, true);
    g_doorFeedPosted = true;
}
// DLS stage feed: the same single-line rule as the door feed —
// hitting a new stage erases the previous stage line instead of
// stacking stage history over the minimap (StarkillerVv's spec:
// "delete previous stage text when hitting a new one"). Only the
// stage-change announcement posts through here, with its own handle;
// duty, garage, door and error notifications keep stacking via
// Notify() / NotifyDoor() exactly as before.
int32_t g_stageFeedHandle = 0;
bool g_stageFeedPosted = false;
void NotifyStage(const char* text) {
    if (g_stageFeedPosted && ThefeedRemoveReady())
        HUD::THEFEED_REMOVE_ITEM(g_stageFeedHandle);
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    g_stageFeedHandle =
        HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, true);
    g_stageFeedPosted = true;
}
// Mute/unmute feed (the mute toggle in DlsTick — hold D-pad
// Down, or hold D-pad Left while the DLS setting is Off): the
// same single-instance rule, with the mute feed's OWN handle.
// "Siren muted" and "Siren sound on" are posted ONLY through
// here, so each new toggle retires the previous line before
// posting — the two can never be in the feed at the same time.
int32_t g_muteFeedHandle = 0;
bool g_muteFeedPosted = false;
void NotifyMute(const char* text) {
    if (g_muteFeedPosted && ThefeedRemoveReady())
        HUD::THEFEED_REMOVE_ITEM(g_muteFeedHandle);
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    g_muteFeedHandle =
        HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, true);
    g_muteFeedPosted = true;
}
// Tone feed (ELS-way tone selection in DlsTick — D-pad Down
// tap steps and burst auto-reverts): the same single-instance
// rule, with the tone feed's OWN handle, in the same
// bottom-left family as the stage and mute lines (his
// single-helptext rule: one line at a time, each new tone
// line retires the previous one in place).
int32_t g_toneFeedHandle = 0;
bool g_toneFeedPosted = false;
void NotifyTone(const char* text) {
    if (g_toneFeedPosted && ThefeedRemoveReady())
        HUD::THEFEED_REMOVE_ITEM(g_toneFeedHandle);
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    g_toneFeedHandle =
        HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, true);
    g_toneFeedPosted = true;
}
int RoundToInt(float v) { return int(v + (v >= 0.0f ? 0.5f : -0.5f)); }

// Small fixed-buffer string builder (no heap, no libc formatting).
// Capacity is a template parameter so each use gets the size it
// needs: the default StrBuf (640) covers menu rows and one-line feed
// messages, the self-test report composes into a ReportBuf with real
// headroom. `overflowed` latches the first time a character has to be
// dropped, so a too-small buffer is detectable by the caller instead
// of silently clipping its output.
// The self-test report's compose buffer: the full report measures
// ~660 B with every numeric field at a realistic width (~710 B at
// the absolute widest), so 2048 leaves roughly 3x headroom.

// ---------- civilian face pairing (snapshot infrastructure) ------------------
// The civilian face pairing (built as EUP Stage 2, 2026-10-20,
// docs/EUP-LOCKER-PREP.md steps 4+5; the EUP locker it arrived
// with is PARKED as of 2026-10-21 — src/parked/eup_parked.h —
// but the pairing is snapshot correctness, not EUP surface,
// and stays fully active: CaptureFace / SaveCapturedFace /
// RestoreFaceApply below are called by the duty machine and
// the locker scene). Every head/hair native used here was
// verified three-way on 2026-10-20 (dev_ng
// commands_ped.sch hashes == SDK natives.h hashes == host
// native-index registered:true): SET_PED_HEAD_BLEND_DATA
// 0x58aec6e61e9195c4, GET_PED_HEAD_BLEND_DATA
// 0xce44afeba40e631e, SET_PED_HEAD_OVERLAY 0xeea4716bed50e70e,
// GET_PED_HEAD_OVERLAY 0x524d86f94d41f595,
// SET_PED_HEAD_OVERLAY_TINT 0x091c6c826ff1f4bf,
// SET_HEAD_BLEND_EYE_COLOR 0xad6af909b76be761,
// GET_HEAD_BLEND_EYE_COLOR 0x60aee53eba7fb84e,
// SET_PED_HAIR_TINT 0x549d1c729f88a5f3 (the two tint setters
// are exercised only by the parked skin appliers). The blend
// struct is dev_ng's scrPedHeadBlendData
// (commands_ped.sch:14): 6 INT + 3 FLOAT + BOOL isParent =
// 40 B with padding. No probe gate is needed — all eight are
// registered:true (the one related getter that is NOT,
// GET_PED_HAIR_TINT, is never called: hair tint has no
// getter on this build, see FaceStore).
constexpr uint32_t kFreemodeMale = 0x705E61F2u;   // mp_m_freemode_01
constexpr uint32_t kFreemodeFemale = 0x9C9EFFD8u; // mp_f_freemode_01
bool IsFreemodeModel(uint32_t model) {
    return model == kFreemodeMale || model == kFreemodeFemale;
}
// Stations-log pushes defined with the station-log section
// (their rings live there); forward-declared for the duty
// machine here.
void FaceLogRestored(uint32_t token, int32_t overlays);
void FaceLogSkipped(const char* reason);
void FaceLogSaveFailed(uint32_t token);

struct HeadBlendData {
    int32_t head0 = 0, head1 = 0, head2 = 0;
    int32_t tex0 = 0, tex1 = 0, tex2 = 0;
    float headBlend = 0.0f, texBlend = 0.0f, varBlend = 0.0f;
    bool isParent = false;
    uint8_t pad[3]{};
};
static_assert(sizeof(HeadBlendData) == 40,
              "scrPedHeadBlendData must stay 40 bytes");

// Capture the civilian's face into the FaceStore, paired to
// snapshot `s` by token: the token is derived at capture time
// and written into BOTH records in this one flow (s.faceToken
// here, before the caller serializes the snapshot; the face
// record carries the same token). The face is present only
// when the ped is a freemode model AND the blend read
// succeeds; a non-freemode civilian still gets a present=0
// record with the token paired (the pair stays atomic).
// Returns present.
bool CaptureFace(Ped ped, CivSnapshot& s) {
    const uint32_t model = ENTITY::GET_ENTITY_MODEL(ped);
    uint32_t token =
        uint32_t(MISC::GET_GAME_TIMER()) ^ model ^ 0xFACEu;
    if (token == 0) token = 0xFACEu;
    s.faceToken = token;
    if (!g_faceStore) return false;
    FaceStore& f = *g_faceStore;
    f.token = token;
    f.present = false;
    for (int i = 0; i < 6; ++i) f.blend[i] = 0;
    for (int i = 0; i < 3; ++i) f.blendMix[i] = 0.0f;
    f.isParent = false;
    f.eyeColour = 0;
    for (int i = 0; i < 13; ++i) f.overlay[i] = 0;
    if (!IsFreemodeModel(model)) return false;
    HeadBlendData bd;
    if (!PED::GET_PED_HEAD_BLEND_DATA(ped, &bd)) return false;
    f.blend[0] = bd.head0;
    f.blend[1] = bd.head1;
    f.blend[2] = bd.head2;
    f.blend[3] = bd.tex0;
    f.blend[4] = bd.tex1;
    f.blend[5] = bd.tex2;
    f.blendMix[0] = bd.headBlend;
    f.blendMix[1] = bd.texBlend;
    f.blendMix[2] = bd.varBlend;
    f.isParent = bd.isParent;
    f.eyeColour = PED::GET_HEAD_BLEND_EYE_COLOR(ped);
    for (int32_t slot = 0; slot < 13; ++slot)
        f.overlay[slot] = PED::GET_PED_HEAD_OVERLAY(ped, slot);
    f.present = true;
    return true;
}

// Save the just-captured face at a civilian-capture site:
// a present face that fails to save is a snapshot failure
// (the caller refuses, in its own feed style — this returns
// false); an absent face's failure is log-only (true).
bool SaveCapturedFace(bool present) {
    if (g_faceStore && g_faceStore->Save()) return true;
    if (present) return false;
    FaceLogSaveFailed(g_civ.faceToken);
    return true;
}

// Apply the paired face to the just-restored civilian (the
// FinishRestore / LockerFinishRestore dress step, after
// comps/props): every gate miss skips silently apart from
// its one stations.txt line — story-model civilians always
// take the model/token skip paths.
void RestoreFaceApply(Ped ped) {
    if (g_civ.faceToken == 0) {
        FaceLogSkipped("token");
        return;
    }
    if (!g_faceStore || !g_faceStore->present ||
        g_faceStore->token != g_civ.faceToken) {
        FaceLogSkipped("absent");
        return;
    }
    if (!IsFreemodeModel(g_civ.model)) {
        FaceLogSkipped("model");
        return;
    }
    const FaceStore& f = *g_faceStore;
    PED::SET_PED_HEAD_BLEND_DATA(ped, f.blend[0], f.blend[1], f.blend[2],
                                 f.blend[3], f.blend[4], f.blend[5],
                                 f.blendMix[0], f.blendMix[1],
                                 f.blendMix[2], f.isParent);
    int32_t overlays = 0;
    for (int32_t slot = 0; slot < 13; ++slot) {
        if (f.overlay[slot] < 0) continue;
        // Opacity 1.0 exactly: opacity has no getter on this
        // build (the FaceStore limitation), so the captured
        // value restores at full strength.
        PED::SET_PED_HEAD_OVERLAY(ped, slot, f.overlay[slot], 1.0f);
        ++overlays;
    }
    PED::SET_HEAD_BLEND_EYE_COLOR(ped, f.eyeColour);
    FaceLogRestored(g_civ.faceToken, overlays);
}

// ---------- snapshot capture (tick context) ---------------------------------

void CaptureSnapshot(Ped ped, CivSnapshot& s) {
    s = CivSnapshot{};
    s.model = ENTITY::GET_ENTITY_MODEL(ped);
    s.health = ENTITY::GET_ENTITY_HEALTH(ped);
    s.maxHealth = ENTITY::GET_ENTITY_MAX_HEALTH(ped);
    s.armour = PED::GET_PED_ARMOUR(ped);
    for (int c = 0; c < kSnapComps; ++c) {
        s.comp[c][0] = PED::GET_PED_DRAWABLE_VARIATION(ped, c);
        s.comp[c][1] = PED::GET_PED_TEXTURE_VARIATION(ped, c);
        s.comp[c][2] = PED::GET_PED_PALETTE_VARIATION(ped, c);
    }
    for (int a = 0; a < kSnapProps; ++a) {
        s.prop[a][0] = PED::GET_PED_PROP_INDEX(ped, a);
        s.prop[a][1] = PED::GET_PED_PROP_TEXTURE_INDEX(ped, a);
    }
    s.weaponCount = 0;
    for (int i = 0; i < kAllWeaponCount && s.weaponCount < kSnapWeapons; ++i) {
        const uint32_t hash = kAllWeapons[i];
        if (WEAPON::HAS_PED_GOT_WEAPON(ped, hash, 0)) {
            s.weaponHash[s.weaponCount] = hash;
            s.weaponAmmo[s.weaponCount] =
                WEAPON::GET_AMMO_IN_PED_WEAPON(ped, hash);
            s.weaponCount += 1;
        }
    }
    s.valid = s.model != 0;
}

// The selected loadout's owning agency: the locker's
// Inventory row spans every agency's loadouts (2026-10-19),
// so a pick carries its agency for loadout resolution only —
// the shift's agency (identity, events, names) stays the
// standing g_core.agency. -1 (no locker pick in flight) =
// the standing agency's own list.
int32_t DutyLoadoutAgency() {
    return g_core.loadoutAgency >= 0 ? g_core.loadoutAgency
                                     : g_core.agency;
}

// Inventory resolution: the selected loadout's first ped entry names an
// inventory in the decomp data; fall back to the agency inventory, then
// to "default".
int32_t ResolveInventory(int32_t agency, int32_t loadoutIdx) {
    const AgencyLoadoutsDef& al = kAgencyLoadouts[agency];
    int32_t li = loadoutIdx;
    if (li < 0 || li >= al.count) li = 0;
    const LoadoutDef& lo = al.items[li];
    if (lo.pedCount > 0 && lo.peds[0].inventory >= 0)
        return lo.peds[0].inventory;
    if (al.inventory >= 0) return al.inventory;
    for (int i = 0; i < kInventoryCount; ++i) {
        const char* s = kInventories[i].script;
        if (s[0] == 'd' && s[1] == 'e' && s[2] == 'f' && s[3] == 'a' &&
            s[4] == 'u' && s[5] == 'l' && s[6] == 't' && s[7] == '\0')
            return i; // "default"
    }
    return 0;
}

// ---------- Phase 2 menu hooks (DLS page; defined below) ---------------------
int32_t DlsMenuRowCount();
void DlsMenuRow(int32_t row, const char*& label, StrBuf& value);
void DlsMenuAdjustRow(int32_t row, int32_t dir);
void DlsMenuFooter(StrBuf& out);
// Tools page (RADAR-ALPR.md): Speed Radar toggle, ALPR toggle,
// then the DLS section — the DLS rows above, offset by
// kToolsDlsBase, driven through these hooks by the menu core.
int32_t ToolsMenuRowCount();
void ToolsMenuRow(int32_t row, const char*& label, StrBuf& value);
void ToolsMenuAdjustRow(int32_t row, int32_t dir);
void ToolsMenuFooter(StrBuf& out);
// The Radius row's 1 s feedback ring arm (defined with the
// Tools systems; the menu hooks above call it on a real change).
void ToolsRadiusMarkArm(int32_t radius);
// Phase 4 duty flow (defined in the Phase 4 section): the
// Police Locker's menu hooks and the context holds the menu /
// DoorLock consult.
int32_t LockerMenuRowCount();
void LockerMenuRow(int32_t row, const char*& label, StrBuf& value);
void LockerMenuAdjustRow(int32_t row, int32_t dir);
const char* LockerMenuRowDesc(int32_t row);
void LockerConfirm();
bool LockerOpen(int32_t station);
bool DutyFlowContextHolds();
bool DutyPointHolds();
bool GaragePromptHolds();
bool SceneWantedPreview(uint32_t& modelOut, int32_t& stationOut);
// Selector panel height latch (Phase 4 section): the preview
// tick arms/completes/releases it around a staged model load.
void SceneLatchArm();
void SceneLatchComplete();
void SceneLatchTick();
void SceneLatchRelease();
// Selector colour/wash helpers (Phase 4 section): the preview
// tick captures a fresh preview's factory colours and washes it
// at creation, before the scene's colour tick can paint it.
void SceneCaptureFactory(Vehicle v);
void SceneWashVehicle(Vehicle v);
// Phase 3 pullover page hooks (defined with the pullover section
// below): the Pullover page heads the stop-management menu — an
// independent menu (section 21), not part of the main menu's
// cycle; LB + Up during a stop opens straight onto it. (LB +
// D-pad Left at the window opens the Traffic Stop menu
// instead — section 25 split the driver interaction into its
// own menu; D-pad Right opened it until the 2026-10-19 swap.)
bool StopActive();
int32_t PulloverMenuRowCount();
void PulloverMenuRow(int32_t row, const char*& label, StrBuf& value);
void PulloverMenuActivateRow(int32_t row);
void PulloverMenuAdjustRow(int32_t row, int32_t dir);
void PulloverMenuFooter(StrBuf& out);
// Walk-up interaction (section 17): the at-the-window context —
// DoorLock reads it to yield its D-pad Right toggle while the
// context holds (defined with the walk-up section below).
bool StopWalkupHolds();
// Vehicle menu (section 20): the combo arm window — DoorLock
// yields its D-pad Right toggle while a Right press sits armed
// by the stop car, exactly as over the other stop contexts
// (defined with the section 20 block below).
bool StopRightArmHolds();
// The vehicle-menu zone test the plain openers consult before
// firing (section 20): officer on foot by the stop car. Defined
// with the section 20 block below.
bool StopNearStopCar(Ped ped, bool ready);
// Stop The Ped menu (section 18): an independent menu
// (section 21), opened by D-pad Right at the ped while a stop's
// driver is out of the car. DoorLock reads StopPedHolds for the
// same D-pad Right yield as the walk-up's (defined with the
// section 18 block).
bool StopPedPageAvailable();
bool StopPedHolds();
// Target-agnostic doctrine (the section 17 preamble's contact
// block, 2026-10-19): the interaction menus bind to a CONTACT
// subject when no formal stop claims the target. StopBegin
// clears any contact (a formal stop owns the interaction
// space), and the ownership predicates below let the contact
// candidate acquisition yield to every other system's actors
// (defined with their own sections, far below).
PersonaRec* StopDriverPersona();
void ContactClear();
bool BackupPedOwned(Ped ped);
bool BackupVehOwned(Vehicle veh);
bool CalloutPedOwned(Ped ped);
bool CalloutVehOwned(Vehicle veh);
bool EmsPatientOwned(Ped ped);
bool PursuitPedOwned(Ped ped);
bool PursuitVehOwned(Vehicle veh);
Vehicle StopVehicleCandidate(Ped ped);
// Traffic Policer (section 19): the per-stop vehicle record is
// rolled at the Request ID reveal (defined with the section 19
// block below); StopRequestIdCore calls it from section 17's
// ground, so it is declared here with the other stop hooks.
void StopRollVehRecord();
// Vehicle services (section 20): StopEnd tears an in-flight
// service call down through this (defined with the section 20
// block below); a responder already departing survives it.
void StopServiceTeardown();
// StopBegin sweeps a stored target-blip handle through the
// verified remover before overwriting it (section 23); the
// remover is defined with StopEnd below.
void StopRemoveBlip(Blip& h);
// The blip graveyard's forget (defined with the graveyard,
// section 23 addendum): a freshly created blip un-condemns
// its handle — blip handles are recycled pool values, and a
// parked handle must never name a live blip.
void BlipGraveyardForget(Blip h);
// The custody route blip (defined with the custody block):
// the graveyard's live-handle guard reads it.
extern Blip g_custodyRouteBlip;
int32_t PedMenuRowCount();
void PedMenuRow(int32_t row, const char*& label, StrBuf& value);
void PedMenuActivateRow(int32_t row);
void PedMenuAdjustRow(int32_t row, int32_t dir);
void PedMenuFooter(StrBuf& out);
// The ped Info subpage (page 24, the section 18 amendment):
// the seven readouts moved off the ped page onto their own
// page inside the Stop The Ped menu — the Traffic Stop
// menu's Info split (page 12), mirrored one family over.
int32_t PedInfoRowCount();
void PedInfoRow(int32_t row, const char*& label, StrBuf& value);
void PedInfoFooter(StrBuf& out);
// Vehicle menu (section 20): an INDEPENDENT menu (section 21)
// — it is not part of the main menu's cycle at all; the D-pad
// Right + A combo by the stop car opens it, its Search sub-page
// rides inside it, and its context dying closes it (defined
// with the section 20 block below).
bool VehiclePageAvailable();
int32_t VehicleMenuRowCount();
void VehicleMenuRow(int32_t row, const char*& label, StrBuf& value);
void VehicleMenuActivateRow(int32_t row);
void VehicleMenuFooter(StrBuf& out);
int32_t SearchMenuRowCount();
void SearchMenuRow(int32_t row, const char*& label, StrBuf& value);
void SearchMenuActivateRow(int32_t row);
void SearchMenuFooter(StrBuf& out);
// The Traffic Stop menu (section 25): its OWN independent menu
// — the section 17 walk-up interaction block, which lived as
// the Driver subpage (page 7) inside the stop-management menu
// from section 21 until StarkillerVv split it out ("Driver tab
// renamed traffic stop. The page should be its own menu"). The
// main page holds the driver actions + the Info entry + Let Go;
// the Info subpage holds the seven readouts (defined with the
// pullover page block below).
bool TrafficStopPageAvailable();
int32_t TrafficStopMenuRowCount();
void TrafficStopMenuRow(int32_t row, const char*& label, StrBuf& value);
void TrafficStopMenuActivateRow(int32_t row);
int32_t TrafficStopQuestionsRowCount();
void TrafficStopQuestionsRow(int32_t row, const char*& label,
                               StrBuf& value);
void TrafficStopQuestionsActivateRow(int32_t row);
void TrafficStopQuestionsFooter(StrBuf& out);
void TrafficStopMenuAdjustRow(int32_t row, int32_t dir);
void TrafficStopMenuFooter(StrBuf& out);
int32_t TrafficStopInfoRowCount();
void TrafficStopInfoRow(int32_t row, const char*& label, StrBuf& value);
void TrafficStopInfoFooter(StrBuf& out);
// The Tests subpage (section 21): the Stop The Ped menu's
// second page — the tests and the citation pair, moved off the
// ped page in the same split (defined with the ped page block
// below).
bool TestsPageAvailable();
int32_t TestsMenuRowCount();
void TestsMenuRow(int32_t row, const char*& label, StrBuf& value);
void TestsMenuActivateRow(int32_t row);
void TestsMenuAdjustRow(int32_t row, int32_t dir);
void TestsMenuFooter(StrBuf& out);
// Custody (CUSTODY.md): the pipeline after the cuffs — its page
// is the Stop The Ped menu's third page (family 2), and the
// stop machinery reads these three helpers: StopEnd's release
// must never drive a custody-held driver away, the stopped
// hold's stand-still must not fight a custody task, and
// DoorLock yields D-pad Right wherever a custody press context
// holds (defined with the custody section, below CompuLite).
bool CustodyPageAvailable();
int32_t CustodyMenuRowCount();
void CustodyMenuRow(int32_t row, const char*& label, StrBuf& value);
void CustodyMenuActivateRow(int32_t row);
void CustodyMenuFooter(StrBuf& out);
bool CustodyHasEntry(Ped ped);
bool CustodyPedBusy(Ped ped);
Ped CustodyHeldPed();
bool CustodyHolds();
Ped CustodySubjectPed(float range); // the Custody page's
                                    // subject resolution —
                                    // ContactTick's custody
                                    // resolution reads it too
int32_t CustodyCellsContext(Ped officer);
bool CustodyTackleContext(Ped officer, Ped& tgtOut);
bool SvcResponderOwned(Ped ped); // the tow/insurance responder
                                 // driver (VehicleService)
// Callouts menu hooks whose signatures carry StrBuf (declared
// here, past the StrBuf alias): the Dispatch page (15) and the
// Callout page (16) row/footer providers.
void DispatchMenuRow(int32_t row, const char*& label, StrBuf& value);
// Callout Manager row/footer providers (StrBuf signatures —
// declared here, with the other menu providers).
void CalloutMgrMenuRow(int32_t row, const char*& label, StrBuf& value);
void CalloutMgrMenuFooter(StrBuf& out);
void DispatchMenuFooter(StrBuf& out);
void CalloutMenuRow(int32_t row, const char*& label, StrBuf& value);
void CalloutMenuFooter(StrBuf& out);
// Backup menu hooks whose signatures carry StrBuf (same reason):
// the family-7 row/footer providers + the suggestion text the
// Dispatch page renders.
void BackupMenuRow(int32_t row, const char*& label, StrBuf& value);
void BackupMenuFooter(StrBuf& out);
void BackupSuggestionText(StrBuf& out);
void EmsSuggestionText(StrBuf& out);
// Traffic Manager (main menu page 10; defined in the Traffic
// Manager section below): catalog placement, scenes, and the
// traffic behaviour layer. Its tick runs from Run() alongside
// the other subsystem ticks.
int32_t TmMenuRowCount();
void TmMenuRow(int32_t row, const char*& label, StrBuf& value);
void TmMenuActivateRow(int32_t row);
void TmMenuAdjustRow(int32_t row, int32_t dir);
void TmMenuFooter(StrBuf& out);
void TrafficTick();
void TmValidateCatalog();
int32_t TmValidCount();
bool TmSceneSelfTest();
// DUI Checkpoint (a Scene-page operation in the TM section):
// its Scene-row press and the DoorLock yield context.
void ChkPress();
bool ChkPromptHolds();
void ChkMenuRowValue(StrBuf& value);
void ChkMenuAdjustLayout(int32_t dir);
void ChkMenuFooter(StrBuf& out);
bool ChkSelfTest(ChkTestOut& out);

// ----- Welcome screen ------------------------------------------------------
// StarkillerVv's front door (2026-10-19; docs/WELCOME-SCREEN-
// PREP.md): at LSPDNX load — the first player tick after the
// boot self-test passes — a full-screen welcome panel shows
// ONCE per session: the LSPDNX title, a welcoming line + the
// version, the controls census, the duty line, and the skip
// line over a 30 s timer bar. ANY button dismisses it at once
// and the dismissing press is CONSUMED (below); at 30 s it
// dismisses itself. Display only: no world freeze, no camera
// work, nothing captured at the PAD level — the world and every
// supervision tick keep running behind it; only LSPDNX's own
// action reads are gated.
//
// Consumption design, against the shipped plumbing (whose
// just-pressed surface is exactly three helpers + Run()'s own
// menu branches — a grep census, not a hope):
//   - While the gate holds, CtrlJust / StopPadJust / StopHornJust
//     answer false, so every edge-driven action in the mod is
//     blind to the dismiss press — including on the dismiss
//     frame itself, when the game's edge is still fresh for
//     anything that samples later in Run()'s order.
//   - Run()'s menu block is skipped outright (its LB + Up opener
//     and LB + Right Backup opener read the pad directly).
//   - The two duration classifiers (DlsTick's D-pad Left,
//     HeadlightTick's D-pad Right) sample CtrlDown, which stays
//     TRUTHFUL throughout — a held button keeps reporting held,
//     so no tracker's view of the pad is ever falsified. Their
//     gates carry the welcome term: while it holds they sit in
//     their drop path with the classify-fire suppressed (a
//     press in flight at the arm dies with the screen — the
//     vehicle-gone exception's class), and their sampling
//     branch is unreachable, so no press that starts under the
//     screen is ever measured.
//   - The gate outlives the screen by a SWALLOW TAIL: after a
//     dismiss it stays up until the buttons that were DOWN AT
//     THE DISMISS are back up, because a physical press outlives
//     its edge frame — a tap whose release a duration classifier
//     sampled after an edge-only gate lifted would classify as
//     a fresh press. The tail set is the dismiss frame's own
//     down-mask, never the whole census — a button nobody
//     pressed cannot hold the gate — and the tail is HARD-
//     CAPPED at kWelcomeTailCapMs after the dismiss: a stuck
//     read costs at most that tail, never the session.
//     HARDWARE HISTORY (2026-10-19 15:19, the first version):
//     the tail waited for ALL 59 census ids to read up across
//     the four read variants (236 reads, incl. cross-group and
//     disabled-pressed reads no other code polls at that
//     breadth); at least one id reads permanently down on
//     StarkillerVv's console, the phase machine had no other
//     exit, and the gate latched for the session — D-pad Left,
//     the menu and D-pad Right all dead, exactly the gated
//     paths. The fix is this derived set + the cap + the
//     stations.txt trail (welcome show / dismiss why / gate
//     lift dt / gate failsafe hold=<id>): if a read ever sticks
//     again, the failsafe line names the holding id.
// Net contract: no LSPDNX action fires from any press that
// touches the screen's lifetime, and no tracker desyncs — the
// low-level state (CtrlDown truth, the classifiers' down flags)
// advances on the truth throughout.
//
// Panel: PREBUILT once per session into a flat draw list
// (WelcomeBuildPanel — the boot self-test builds it and counts
// it); per frame while up, the cost is the draws plus ONE rect
// whose width is the timer bar's drain. When the screen is gone
// the tick is a couple of field reads.
constexpr int32_t kWelcomeLifeMs = 30000; // his 30 seconds
constexpr const char* kWelcomeVersion = "v0.9.6"; // his version
// designation (2026-10-29): the frozen v0.9 candidate is the
// release of record; this update is 0.9.1, shown on the welcome
// home page as the badge in WelcomeBuildPanel (his order).
struct WlItem {
    int32_t kind = 0; // 0 rect · 1 text · 2 text centred ·
                      // 3 title (font 4) · 4 panel sprite-or-rect
                      // · 5 band sprite-or-rect · 6 timer fill
    float x = 0, y = 0, w = 0, h = 0; // rects: centre + size;
                      // texts: draw pos; kind 6: LEFT edge x,
                      // centre y, FULL width w, height h
    float scale = 0;
    int32_t r = 255, g = 255, b = 255, a = 255; // draw colour /
                      // sprite tint
    int32_t fr = 0, fg = 0, fb = 0, fa = 0; // rect fallback
                      // (sprite kinds only)
    const char* text = nullptr;
};
constexpr int32_t kWelcomeMaxItems = 36;
WlItem g_welcomeItems[kWelcomeMaxItems];
int32_t g_welcomeItemCount = 0;
constexpr int32_t kWelcomeTailCapMs = 2000; // the swallow
// tail's hard cap after ANY dismiss (button or timeout): the
// gate force-lifts at dismiss + this, whatever the pad reads.
struct WelcomeState {
    int32_t phase = 0; // 0 pending · 1 up · 2 tail · 3 done
    int32_t showAt = 0;
    int32_t dismissAt = 0; // stamped at the dismiss (phase 1->2)
    uint64_t tailMask = 0; // census indices down at the dismiss
                           // frame (bit i = kWelcomeCensus[i]);
                           // the tail waits on these ids only
    bool built = false;
};
WelcomeState g_welcome;

// The controls table (the prep's census, headline rows only).
struct WlRow {
    const char* label;
    const char* bind;
    const char* note;
};
constexpr WlRow kWelcomeRows[] = {
    {"Open menu", "LB + D-pad Up", nullptr},
    {"Backup menu", "LB + D-pad Right", nullptr},
    {"CompuTeLink", "D-pad Up",
     "(computer in a police car, tablet on foot)"},
    {"Siren stages", "D-pad Left", "(tap: on + next, hold: off)"},
    {"Siren tones", "D-pad Down", "(tap: next tone, hold: mute)"},
    {"Speak / interact", "D-pad Right",
     "(at a driver window or a ped)"},
    {"Vehicle options", "D-pad Right + A", "(by the car)"},
    {"Tackle", "D-pad Right", "(while sprinting at a fleeing ped)"},
};
constexpr int32_t kWelcomeRowCount =
    int32_t(sizeof(kWelcomeRows) / sizeof(kWelcomeRows[0]));

// The dismiss census: every id that carries one of the pad's
// buttons in some context — the frontend family (group 2, the
// menu's own proven reads) plus the group-0 gameplay aliases
// from MenuCaptureInput's resolution, the phone family, and the
// stick clicks (R3 = LOOK_BEHIND / VEH_LOOK_BEHIND; the L3
// family rides SPRINT / DUCK). The on-foot D-pad edge does not
// reliably report on group 2 (section 21.8), so the aliases
// are load-bearing, not decoration. NOT buttons, so NOT in the
// census: the triggers (24/25, 71/72, 207/208) and the stick
// AXES — squeezing a trigger or moving a stick never dismisses.
// Ids 51 (INPUT_CONTEXT) and 85 (INPUT_VEH_RADIO_WHEEL) stay
// out on the tree's verified-only rule (their pad bindings are
// undecidable from the headers); X is covered by frontend 203.
constexpr int32_t kWelcomeCensus[] = {
    // frontend family
    kCtrlDown, kCtrlUp, kCtrlLeft, kCtrlRight, // D-pad
    kCtrlAccept, kCtrlCancel, kCtrlX, kCtrlY,  // face
    kCtrlLb, kCtrlRb,                          // bumpers
    kCtrlFrontendPause, kCtrlFrontendPauseAlt, // + / -
    // stick clicks
    kCtrlLookBehind, kCtrlVehLookBehind, kCtrlDuck,
    // A family (group-0 aliases)
    kCtrlSprint, kCtrlJump, kCtrlEnter, kCtrlCellphoneSelect,
    kCtrlPushbikePedal, kCtrlPushbikeSprint, kCtrlParachuteDeploy,
    // B family
    kCtrlReload, kCtrlMeleeLight, kCtrlMeleeHeavy,
    kCtrlMeleeAlternate, kCtrlMeleeAttack1, kCtrlMeleeAttack2,
    kCtrlVehCinCam, kCtrlCellphoneCancel,
    // Y in a vehicle
    kCtrlVehExit,
    // D-pad group-0 aliases
    kCtrlPhone, kCtrlCellphoneUp, kCtrlCellphoneDown,
    kCtrlCellphoneLeft, kCtrlCellphoneRight,
    kCtrlCellphoneScrollFwd, kCtrlCellphoneScrollBack,
    kCtrlCharacterWheel, kCtrlMultiplayerInfo, kCtrlTalk,
    kCtrlDetonate, kCtrlVehHeadlight, kCtrlVehHotwireLeft,
    kCtrlVehHotwireRight, kCtrlVehNextRadio, kCtrlVehPrevRadio,
    kCtrlVehNextRadioTrack, kCtrlVehPrevRadioTrack,
    // LB aliases
    kCtrlSelectWeapon, kCtrlThrowGrenade, kCtrlVehAim,
    kCtrlVehFlyYawLeft, kCtrlParachuteBrakeLeft,
    // RB aliases
    kCtrlCover, kCtrlVehAttack, kCtrlVehHandbrake,
    kCtrlVehFlyYawRight, kCtrlParachuteBrakeRight,
};
constexpr int32_t kWelcomeCensusCount =
    int32_t(sizeof(kWelcomeCensus) / sizeof(kWelcomeCensus[0]));

bool WelcomePadJust(int32_t id) {
    return PAD::IS_CONTROL_JUST_PRESSED(0, id) ||
           PAD::IS_CONTROL_JUST_PRESSED(2, id) ||
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, id) ||
           PAD::IS_DISABLED_CONTROL_JUST_PRESSED(2, id);
}
bool WelcomePadDown(int32_t id) {
    return PAD::IS_CONTROL_PRESSED(0, id) ||
           PAD::IS_CONTROL_PRESSED(2, id) ||
           PAD::IS_DISABLED_CONTROL_PRESSED(0, id) ||
           PAD::IS_DISABLED_CONTROL_PRESSED(2, id);
}
// The first census id with a fresh edge this frame, or -1:
// the dismiss scan (any hit dismisses) and the dismiss log's
// named cause in one read.
int32_t WelcomeJustId() {
    for (int32_t i = 0; i < kWelcomeCensusCount; ++i)
        if (WelcomePadJust(kWelcomeCensus[i]))
            return kWelcomeCensus[i];
    return -1;
}
// The census down-set as a bitmask over census indices: the
// dismiss frame snapshots this as the swallow tail's wait set.
uint64_t WelcomeDownMask() {
    uint64_t m = 0;
    for (int32_t i = 0; i < kWelcomeCensusCount; ++i)
        if (WelcomePadDown(kWelcomeCensus[i])) m |= 1ull << i;
    return m;
}

WlItem& WlAdd() { return g_welcomeItems[g_welcomeItemCount++]; }
void WlRect(int32_t kind, float x, float y, float w, float h,
            int32_t r, int32_t g, int32_t b, int32_t a) {
    WlItem& it = WlAdd();
    it.kind = kind;
    it.x = x; it.y = y; it.w = w; it.h = h;
    it.r = r; it.g = g; it.b = b; it.a = a;
}
void WlText(int32_t kind, const char* text, float x, float y,
            float scale, int32_t r, int32_t g, int32_t b) {
    WlItem& it = WlAdd();
    it.kind = kind;
    it.text = text;
    it.x = x; it.y = y; it.scale = scale;
    it.r = r; it.g = g; it.b = b; it.a = 255;
}

// The controls table's bind column: the item builder places
// the bind texts here and the icon pass (WelcomeDrawBindIcons)
// starts its glyph sequences at the same x — one constant, so
// the text and glyph layouts can never drift apart.
constexpr float kWelcomeBindX = 0.545f;

// The controls table's row geometry, shared the same way:
// the item builder (WelcomeBuildPanel) places each row's
// texts at kWelcomeRowY0 + i * kWelcomeRowStep and the icon
// pass centres its glyphs on the same lines. The step grew
// 0.052 -> 0.055 with the glyphs' aspect fix (2026-11-08,
// "welcome page can be taller np"); the last row's line is
// then 0.330 + 6 * 0.055 = 0.660, still clear of the duty
// line at 0.694.
constexpr float kWelcomeRowY0 = 0.330f;
// 8 rows (2026-11-15: Siren tones row added) must end where 7
// ended — the duty line sits at 0.694, so the step shrinks from
// 0.055 to 0.047 and the last row stays at 0.659, keeping its
// clearance. The icon pass reads the same constants, so the
// glyphs track the rows.
constexpr float kWelcomeRowStep = 0.047f;

// Builds the draw list once (idempotent). Geometry is the menu
// family's: chrome-blue band (32,98,170) with the light-blue
// hairline (140,200,255), labels (225,232,238), values
// (170,195,220), dim notes (148,166,184) — on a wider stage,
// since a welcome panel is not a 0.265 menu. The two sprite
// items are CompuLite's exact pairs: gradient_bgd tinted
// (26,40,66) over its (10,15,24) rect twin, and
// header_gradient_script over the band blue.
int32_t WelcomeBuildPanel() {
    if (g_welcome.built) return g_welcomeItemCount;
    g_welcomeItemCount = 0;
    // Type scale (his hardware verdict, 2026-10-19 16:02,
    // clarified 16:03): the "Welcome to LSPDNX" heading is the
    // HERO line (0.34 -> 0.72) and all body text grows with it
    // (rows 0.30 -> 0.36, duty 0.28 -> 0.34, skip 0.30 ->
    // 0.40); the header-band LSPDNX wordmark keeps its shipped
    // treatment. The panel widens/tallens so the larger type
    // fits cleanly — structure, content and the 30-element
    // census are unchanged.
    const float x0 = 0.190f, w = 0.620f, cx = 0.500f, top = 0.130f;
    const float labelX = x0 + 0.014f;
    // Backdrop: the whole screen dimmed behind the panel.
    WlRect(0, 0.5f, 0.5f, 1.0f, 1.0f, 4, 6, 10, 190);
    // Panel body + title band (sprite-or-rect).
    {
        WlItem& it = WlAdd();
        it.kind = 4;
        it.x = cx; it.y = top + 0.350f; it.w = w; it.h = 0.700f;
        it.r = 26; it.g = 40; it.b = 66; it.a = 235;
        it.fr = 10; it.fg = 15; it.fb = 24; it.fa = 235;
    }
    {
        WlItem& it = WlAdd();
        it.kind = 5;
        it.x = cx; it.y = top + 0.034f; it.w = w; it.h = 0.068f;
        it.r = 32; it.g = 98; it.b = 170; it.a = 255;
        it.fr = 32; it.fg = 98; it.fb = 170; it.fa = 255;
    }
    WlRect(0, cx, top + 0.0695f, w, 0.003f, 140, 200, 255, 255);
    WlText(3, "LSPDNX", labelX, top + 0.015f, 0.64f, 255, 255, 255);
    WlText(1, "Welcome to LSPDNX", labelX, 0.214f, 0.72f, 190, 220,
           250);
    // Version badge (his order 2026-10-29: "Add v0.9.1 on the
    // homepage of the mod, make it pretty"): the version leaves
    // its old small dim line for a chrome-blue chip — the title
    // band's own recipe (band blue 32,98,170 with the
    // light-blue 140,200,255 hairline under it), the version
    // itself centred in the chip in white at 0.42. 2026-11-15
    // his order: "Place version number on the same line of
    // welcome to lspdnx but place it at the end of the line" —
    // the chip moves off its old line under the hero (centre y
    // 0.285) onto the hero's own line, right-aligned to the
    // panel's right inset (0.796 = x0 + w - 0.014, mirroring
    // labelX on the left), vertically centred on the hero
    // (hero top 0.214 + 0.034 x 0.72 = 0.2385). Chip size
    // unchanged: height 0.042 (spans 0.2175-0.2595, clear of
    // the title band's hairline at 0.1995 and the first
    // controls row at 0.330); width 0.110 against the
    // version's worst-case audited width (MenuTextEm("v0.9.1")
    // = 2.724 em x kMenuK 0.034 x 0.42 = 0.039) — even padding
    // on both sides. The hero ends at labelX + 9.613 em x
    // 0.034 x 0.72 = 0.439, so the chip's left edge (0.686)
    // clears it by 0.247. The centred text's y follows the
    // tree's chip calibration (bar centre minus ~0.034 x
    // scale: the corner-hint bar and the menu's bumper chips).
    // Draw order is load-bearing: chip, hairline, then the
    // text over both. Item count unchanged (30 -> 32 of 36).
    const float heroCy = 0.214f + 0.034f * 0.72f; // 0.2385
    const float chipCx = x0 + w - 0.014f - 0.055f; // 0.741
    WlRect(0, chipCx, heroCy, 0.110f, 0.042f, 32, 98, 170, 255);
    WlRect(0, chipCx, heroCy + 0.021f, 0.110f, 0.003f, 140, 200,
           255, 255);
    WlText(2, kWelcomeVersion, chipCx, heroCy - 0.034f * 0.42f,
           0.42f, 255, 255, 255);
    // Controls table.
    for (int32_t i = 0; i < kWelcomeRowCount; ++i) {
        const WlRow& row = kWelcomeRows[i];
        const float y = kWelcomeRowY0 + float(i) * kWelcomeRowStep;
        WlText(1, row.label, labelX, y, 0.36f, 225, 232, 238);
        if (row.note)
            WlText(1, row.note,
                   labelX + MenuTextEm(row.label) * kMenuK * 0.36f +
                       0.008f,
                   y, 0.36f, 148, 166, 184);
        WlText(1, row.bind, kWelcomeBindX, y, 0.36f, 170, 195,
               220);
    }
    // Duty line (his words) + the verbatim skip line + the bar.
    WlText(2,
           "Go to any police station to get on duty — the locker "
           "room starts your shift.",
           cx, 0.694f, 0.34f, 255, 255, 255);
    WlText(2, "Press any button to skip/continue", cx, 0.734f,
           0.40f, 190, 220, 250);
    WlRect(0, cx, 0.782f, w - 0.028f, 0.012f, 16, 22, 33, 255);
    {
        WlItem& it = WlAdd(); // the timer fill (kind 6)
        it.kind = 6;
        it.x = x0 + 0.014f; // LEFT edge
        it.y = 0.782f;
        it.w = w - 0.028f; // full width; drawn width drains
        it.h = 0.012f;
        it.r = 140; it.g = 200; it.b = 255; it.a = 255;
    }
    g_welcome.built = true;
    return g_welcomeItemCount;
}

// The icon pass's half of the controls table (btnicons): the
// bind items stay in the draw list verbatim — the boot
// self-test censuses them there (WelcomeSelfTest's sawBind) —
// so the swap is a DRAW-time decision: with the glyphs ready,
// a bind item whose string parses fully into icons is skipped
// in WelcomeDraw and its glyphs are drawn by
// WelcomeDrawBindIcons after the item pass. A bind that does
// not parse keeps its text even in icon mode.
bool WelcomeBindUseIcons(const char* text) {
    if (!text) return false;
    for (int32_t i = 0; i < kWelcomeRowCount; ++i) {
        if (text != kWelcomeRows[i].bind) continue;
        BtnIcon icons[4];
        return BtnParseBind(text, icons, 4) > 0;
    }
    return false;
}

// The controls table's binds as glyph sequences (his order,
// 2026-11-08), starting at the bind column and centred on
// each row's text line (the corner hint's calibration: text
// at scale s sits centred 0.0334 x s under its draw y; the
// rows draw at 0.36, so the centre is y + 0.0120).
void WelcomeDrawBindIcons() {
    BtnIconsBeginSurface(0);
    // Glyph height 0.037 (0.034 before the aspect fix); the
    // sequence advances by the glyphs' compensated on-screen
    // width plus the same 0.006 gap the flat layout used.
    const float kGlyphH = 0.037f;
    const float kGlyphW = BtnIconWidth(kGlyphH);
    for (int32_t i = 0; i < kWelcomeRowCount; ++i) {
        const WlRow& row = kWelcomeRows[i];
        BtnIcon icons[4];
        const int32_t n = BtnParseBind(row.bind, icons, 4);
        if (n <= 0) continue;
        const float cy = kWelcomeRowY0 + float(i) * kWelcomeRowStep +
                         0.0120f;
        for (int32_t k = 0; k < n; ++k)
            BtnDrawIcon(icons[k],
                        kWelcomeBindX + kGlyphW * 0.5f +
                            float(k) * (kGlyphW + 0.006f),
                        cy, kGlyphH, 1.0f);
    }
}

void WelcomeDraw(float frac) {
    const bool txd = g_cn.drawSprite &&
                     GRAPHICS::HAS_STREAMED_TEXTURE_DICT_LOADED(
                         "commonmenu");
    for (int32_t i = 0; i < g_welcomeItemCount; ++i) {
        const WlItem& it = g_welcomeItems[i];
        switch (it.kind) {
            case 0:
                GRAPHICS::DRAW_RECT(it.x, it.y, it.w, it.h, it.r,
                                    it.g, it.b, it.a, false);
                break;
            case 1:
                if (BtnIconsReady() &&
                    WelcomeBindUseIcons(it.text))
                    break; // drawn as glyphs after the pass
                DrawText(it.text, it.x, it.y, it.scale, it.r, it.g,
                         it.b);
                break;
            case 2:
                DrawTextC(it.text, it.x, it.y, it.scale, it.r, it.g,
                          it.b);
                break;
            case 3:
                DrawTextF(it.text, it.x, it.y, it.scale, 4, it.r,
                          it.g, it.b);
                break;
            case 4:
            case 5:
                if (txd)
                    GRAPHICS::DRAW_SPRITE(
                        "commonmenu",
                        it.kind == 4 ? "gradient_bgd"
                                     : "header_gradient_script",
                        it.x, it.y, it.w, it.h, 0.0f, it.r, it.g,
                        it.b, it.a, false, false);
                else
                    GRAPHICS::DRAW_RECT(it.x, it.y, it.w, it.h,
                                        it.fr, it.fg, it.fb, it.fa,
                                        false);
                break;
            case 6: {
                const float fw = it.w * frac;
                if (fw > 0.0005f)
                    GRAPHICS::DRAW_RECT(it.x + fw * 0.5f, it.y, fw,
                                        it.h, it.r, it.g, it.b,
                                        it.a, false);
                break;
            }
            default: break;
        }
    }
    if (BtnIconsReady()) WelcomeDrawBindIcons();
}

// Runs at the top of Run()'s loop, before every input consumer.
// Returns the frame's gate verdict (also published to
// g_welcomeGate for the helpers/classifiers). Shows the screen
// on the first player tick after the boot self-test finished;
// once-only — phase never returns to pending. Gate publication
// is TOTAL: every path through this function leaves
// g_welcomeGate holding this frame's verdict — no exit keeps a
// stale true.
bool WelcomeTick(bool selfTestDone) {
    WelcomeState& s = g_welcome;
    if (s.phase == 0) {
        g_welcomeGate = false;
        if (!selfTestDone) return false;
        Ped ped = 0;
        if (!PlayerReady(ped) || g_menu.open) return false;
        WelcomeBuildPanel();
        EnsureMenuTitleFont();
        if (g_cn.reqTxd)
            GRAPHICS::REQUEST_STREAMED_TEXTURE_DICT("commonmenu",
                                                    false);
        s.showAt = MISC::GET_GAME_TIMER();
        s.phase = 1;
        g_welcomeGate = true;
        CaptureReplayControls();
        g_welcomeLog.shown = true;
        g_stationLogDirty = true;
        WelcomeDraw(1.0f);
        return true;
    }
    if (s.phase == 1) {
        const int32_t now = MISC::GET_GAME_TIMER();
        const int32_t elapsed = now - s.showAt;
        g_welcomeGate = true;
        CaptureReplayControls();
        const bool timeout = elapsed >= kWelcomeLifeMs;
        const int32_t justId = timeout ? -1 : WelcomeJustId();
        if (timeout || justId >= 0) {
            // Dismissed: the gate holds this frame and through
            // the swallow tail below. The tail's wait set is
            // snapshotted NOW — the ids down at this frame
            // (the dismissing press among them), never the
            // whole census.
            s.phase = 2;
            s.dismissAt = now;
            s.tailMask = WelcomeDownMask();
            g_welcomeLog.dismissed = true;
            g_welcomeLog.dismissWhy = timeout ? -1 : justId;
            g_stationLogDirty = true;
            return true;
        }
        WelcomeDraw(1.0f - float(elapsed) / float(kWelcomeLifeMs));
        return true;
    }
    if (s.phase == 2) {
        // The swallow tail: the gate holds while any id from
        // the dismiss frame's down-set is still down — and for
        // at most kWelcomeTailCapMs after the dismiss, whatever
        // the reads say (the failsafe: a stuck read costs the
        // cap, never the session — the 2026-10-19 15:19 latch).
        CaptureReplayControls();
        const int32_t now = MISC::GET_GAME_TIMER();
        const int32_t dt = now - s.dismissAt;
        const uint64_t still = s.tailMask & WelcomeDownMask();
        if (still != 0 && dt < kWelcomeTailCapMs) {
            g_welcomeGate = true;
            return true;
        }
        if (still != 0) {
            // The cap fired with ids still down: name the first
            // holder for the log, then lift anyway.
            int32_t idx = 0;
            while (idx < kWelcomeCensusCount &&
                   !(still & (1ull << idx)))
                ++idx;
            g_welcomeLog.failsafe = true;
            g_welcomeLog.holdId =
                idx < kWelcomeCensusCount ? kWelcomeCensus[idx]
                                          : -1;
        }
        s.phase = 3;
        g_welcomeLog.lifted = true;
        g_welcomeLog.liftMs = dt;
        g_stationLogDirty = true;
        g_welcomeGate = false;
        return false;
    }
    // Phase 3: done for the session.
    g_welcomeGate = false;
    return false;
}

bool WlStrEq(const char* a, const char* b) {
    if (!a || !b) return a == b;
    int32_t i = 0;
    while (a[i] && b[i] && a[i] == b[i]) ++i;
    return a[i] == b[i];
}

// The boot self-test's welcome check (stage 3): the builder's
// shape — element census, the 7 controls rows present with
// their bindings, the verbatim duty + skip lines, exactly one
// timer fill, the 30 s lifetime, the swallow tail's shape (the
// census fits the u64 down-mask, the hard cap is the shipped
// 2 s, the tail state at rest is empty), and the
// once-per-session state at rest (pending, gate down — the
// show is stage 4's business, strictly after this test has
// finished).
bool WelcomeSelfTest(int32_t& elemsOut, int32_t& censusOut) {
    const int32_t n = WelcomeBuildPanel();
    elemsOut = n;
    censusOut = kWelcomeCensusCount;
    bool ok = n > 0 && n <= kWelcomeMaxItems &&
              kWelcomeRowCount == 8 && kWelcomeLifeMs == 30000 &&
              kWelcomeCensusCount <= 64 &&
              kWelcomeTailCapMs == 2000 &&
              g_welcome.phase == 0 && !g_welcomeGate &&
              g_welcome.tailMask == 0 && g_welcome.dismissAt == 0;
    int32_t fills = 0;
    bool sawBottom = false, sawDuty = false, sawVersion = false;
    for (int32_t i = 0; i < n; ++i) {
        const WlItem& it = g_welcomeItems[i];
        if (it.kind == 6) ++fills;
        if (!it.text) continue;
        if (WlStrEq(it.text, "Press any button to skip/continue"))
            sawBottom = true;
        if (WlStrEq(it.text,
                    "Go to any police station to get on duty — the "
                    "locker room starts your shift."))
            sawDuty = true;
        if (WlStrEq(it.text, kWelcomeVersion)) sawVersion = true;
    }
    ok = ok && fills == 1 && sawBottom && sawDuty && sawVersion;
    for (int32_t rI = 0; rI < kWelcomeRowCount && ok; ++rI) {
        bool sawLabel = false, sawBind = false;
        for (int32_t i = 0; i < n; ++i) {
            if (WlStrEq(g_welcomeItems[i].text, kWelcomeRows[rI].label))
                sawLabel = true;
            if (WlStrEq(g_welcomeItems[i].text, kWelcomeRows[rI].bind))
                sawBind = true;
        }
        ok = ok && sawLabel && sawBind;
    }
    return ok;
}

// ----- Script GFX render-target pin (phone draw leak) -----
// Every script draw item (rect, sprite, text) is stamped at
// creation with the ambient CScriptHud::scriptTextRenderID,
// and each render pass draws only the items stamped with its
// own target id (game script/script_hud.cpp: SetCommonValues
// stamps m_RenderID = scriptTextRenderID; DrawScriptGraphics
// is called with RTI_MainScreen for the main passes and with
// RTI_PhoneScreen for the phone-screen pass, renderer/
// RenderPhases/RenderPhaseStd.cpp). Real scripts are protected
// by CScriptHud::BeforeThreadUpdate(), which resets the id to
// RTI_MainScreen before EVERY script thread update
// (script_hud.cpp: "Called before every script thread is
// updated"). A SHVNX plugin is NOT a script thread update: the
// host dispatches plugin fibers from its VM-tick hook AFTER
// the host script's tick returns, outside the Before/After
// bracket — so plugin draws inherit whatever id the ambient
// state holds. While the phone is up, the phone UI flow leaves
// RTI_PhoneScreen in the global, and every LSPDNX draw was
// stamped with it: rendered into the phone's screen instead of
// the main screen (StarkillerVv, 2026-11-14; the the original
// build and the MG menu, both real script threads, never
// leaked). The fix replicates BeforeThreadUpdate for the
// plugin: once per loop iteration, before any draw, set the
// render id back to the default (main screen) target through
// the game's own natives — SET_TEXT_RENDER_ID
// (0xcf0e3bb302eac0ea, commands_hud.cpp CommandSetTextRenderId;
// dev_ng commands_hud.sch; SDK natives.h) fed by
// GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID
// (0x56555a9ed8b80dfd, returns RTI_MainScreen). Both natives
// are probe-gated; a miss leaves the pin inert. Draws stay
// visible in place with the phone open, and nothing of ours is
// stamped with the phone target again. TheFeed posts are
// engine feed objects, not stamped script items — they never
// entered the phone target and are untouched.
constexpr uint64_t kHashSetTextRenderId = 0xcf0e3bb302eac0eaULL;
constexpr uint64_t kHashGetDefaultScriptRenderTargetRenderId =
    0x56555a9ed8b80dfdULL;
bool g_gfxPinProbed = false;
bool g_gfxPinLive = false;
void ScriptGfxRenderIdTick() {
    if (!g_gfxPinProbed) {
        g_gfxPinProbed = true;
        g_gfxPinLive =
            nativeIsAvailable(kHashSetTextRenderId) &&
            nativeIsAvailable(kHashGetDefaultScriptRenderTargetRenderId);
        StopLogCp(g_gfxPinLive
                      ? "gfx render id: main-screen pin live"
                      : "gfx render id: pin natives unavailable, inert");
    }
    if (g_gfxPinLive)
        HUD::SET_TEXT_RENDER_ID(
            HUD::GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID());
}

// ---- Tick heartbeat + watchdog (mod-death-after-arrest instrument,
// 2026-11-15) ----
// StarkillerVv's 2026-11-15 session ended with the whole mod dead
// after an arrest + tow + return to the car (only blips left, game
// still running). The code read convicted nothing: every tick path
// in the arrest window is a bounded state machine, the menu's input
// capture is per-frame only, and a stuck-open menu would be visible.
// So instead of a guessed fix, the loop is instrumented: the main
// loop stamps (frame, section, done) every iteration and a second
// cooperative script (the watchdog, registered through the runtime's
// own additional-thread API) watches them. section is the section
// the main loop is currently INSIDE; done is the last section that
// RETURNED. At a stall, section != done names the section the loop
// died inside; section == done names a death at the yield (WAIT)
// after that section completed. The two fibers run cooperatively on
// the game's thread, so the watchdog's own WAIT(0) advancing proves
// the ScriptManager is still scheduling; a frozen main frame with a
// live watchdog proves the MAIN fiber died, not the manager. Disk
// writes are from game-thread fibers only (the nn::fs TLS rule),
// one small file per write.
enum HeartSection : int32_t {
    kHeartLoopTop = 0,   // loop top, just after WAIT(0)
    kHeartRenderPin = 1, // ScriptGfxRenderIdTick
    kHeartMenu = 2,      // welcome gate / menu block
    kHeartStation = 3,   // MrpdIpl / StationAccess / StationBlips /
                         // MrpdWanted + station save
    kHeartDuty = 4,      // phone / prompt / taxi / lock / blip
    kHeartTools = 5,     // CompuLite / Tools / DoorLock
    kHeartDls = 6,       // DlsMemTick / DlsTick / Headlight
    kHeartPullover = 7,  // PulloverTick / ChkTick
    kHeartCustody = 8,   // CustodyTick
    kHeartCallouts = 9,  // CalloutsTick
    kHeartPursuit = 10,  // PursuitTick
    kHeartBackup = 11,   // BackupTick
    kHeartGarage = 12,   // Garage / DutyFlow / Locker / GarageScene /
                         // Traffic
    kHeartApply = 13,    // ApplyPending* / DutyStage / BtnIcons /
                         // recovery / wanted / personas / self-test /
                         // duty-store save
    kHeartDraw = 14,     // CornerHintDraw + frame counter
};
static volatile uint32_t g_heartFrame = 0;
static volatile int32_t g_heartSection = 0;
static volatile int32_t g_heartDone = 0;
static bool g_heartWatchdogStarted = false;
static bool g_heartWatchdogOk = false;

static const char* HeartSectionName(int32_t s) {
    switch (s) {
        case kHeartLoopTop: return "loop-top";
        case kHeartRenderPin: return "render-pin";
        case kHeartMenu: return "menu";
        case kHeartStation: return "station";
        case kHeartDuty: return "duty";
        case kHeartTools: return "tools";
        case kHeartDls: return "dls";
        case kHeartPullover: return "pullover";
        case kHeartCustody: return "custody";
        case kHeartCallouts: return "callouts";
        case kHeartPursuit: return "pursuit";
        case kHeartBackup: return "backup";
        case kHeartGarage: return "garage";
        case kHeartApply: return "apply";
        case kHeartDraw: return "draw";
        default: return "unknown";
    }
}

// The main loop's own heartbeat file: overwritten every second from
// the tick, regardless of log dirtiness, so a frozen file means the
// loop stopped — not that nothing was logged. One line:
// frame=<n> section=<name> done=<name> timer=<ms>
static void HeartbeatSave(uint32_t now) {
    StrBuf line;
    line.Add("frame=");
    line.Num(int32_t(g_heartFrame));
    line.Add(" section=");
    line.Add(HeartSectionName(g_heartSection));
    line.Add(" done=");
    line.Add(HeartSectionName(g_heartDone));
    line.Add(" timer=");
    line.Num(int32_t(now));
    (void)scriptSaveFile("heartbeat.txt", line.buf, size_t(line.len));
}

static void WatchdogWriteStall(uint32_t frame, int32_t section,
                               int32_t done, uint32_t now) {
    StrBuf line;
    line.Add("MAIN TICK STALLED frame=");
    line.Num(int32_t(frame));
    line.Add(" section=");
    line.Add(HeartSectionName(section));
    line.Add(" done=");
    line.Add(HeartSectionName(done));
    line.Add(" timer=");
    line.Num(int32_t(now));
    (void)scriptSaveFile("stall.txt", line.buf, size_t(line.len));
}

// The watchdog fiber: wakes every frame, samples the heartbeat at
// most once per game second. The game timer freezes across loads
// and the MP transition, so no sample (and no stall verdict) is
// taken while it is frozen — a stall is only named while the game
// itself is running. Stall = the main frame unchanged across 5
// sampled seconds. The stall line goes to stall.txt (written ONLY
// on a stall, so it persists); the alive line goes to watchdog.txt
// every 60 s (proving this fiber is alive even when the main loop
// is healthy). If watchdog.txt keeps advancing while heartbeat.txt
// is frozen, the main fiber died and the manager lives. If both
// freeze, both fibers (or the manager) are down.
static void TickWatchdog() {
    uint32_t lastFrame = 0xFFFFFFFFu;  // sentinel: baseline not seen
    uint32_t lastSampleAt = 0;
    uint32_t lastChangeAt = 0;
    uint32_t lastStallWriteAt = 0;
    uint32_t lastAliveWriteAt = 0;
    bool stalled = false;
    for (;;) {
        WAIT(0);
        const uint32_t now = uint32_t(MISC::GET_GAME_TIMER());
        if (int32_t(now - lastSampleAt) < 1000) continue;
        lastSampleAt = now;
        const uint32_t frame = g_heartFrame;
        const int32_t section = g_heartSection;
        const int32_t done = g_heartDone;
        if (lastFrame == 0xFFFFFFFFu) {
            // Baseline: the main loop may not have run yet.
            lastFrame = frame;
            lastChangeAt = now;
            continue;
        }
        if (frame != lastFrame) {
            lastFrame = frame;
            lastChangeAt = now;
            stalled = false;
        }
        if (!stalled && int32_t(now - lastChangeAt) >= 5000) {
            stalled = true;
            WatchdogWriteStall(frame, section, done, now);
            lastStallWriteAt = now;
        } else if (stalled &&
                   int32_t(now - lastStallWriteAt) >= 30000) {
            // Repeat while stalled so the file stays fresh.
            WatchdogWriteStall(frame, section, done, now);
            lastStallWriteAt = now;
        }
        if (int32_t(now - lastAliveWriteAt) >= 60000) {
            StrBuf line;
            line.Add("watchdog alive frame=");
            line.Num(int32_t(frame));
            line.Add(" section=");
            line.Add(HeartSectionName(section));
            line.Add(" done=");
            line.Add(HeartSectionName(done));
            line.Add(" timer=");
            line.Num(int32_t(now));
            (void)scriptSaveFile("watchdog.txt", line.buf,
                                 size_t(line.len));
            lastAliveWriteAt = now;
        }
    }
}

void Run() {
    DutyStore dutyStore;
    CivStore civStore;
    DlsPickStore dlsPickStore;
    CpStore cpStore;
    OutfitStore outfitStore;
    LastDutyStore lastDutyStore;
    TmStore tmStore;
    PersonsStore personsStore;
    DocketStore docketStore;
    ToolsStore toolsStore;
    CalloutStore calloutStore;
    BackupStore backupStore;
    PursuitStore pursuitStore;
    FaceStore faceStore;
    g_dutyStore = &dutyStore;
    g_civStore = &civStore;
    g_dlsPickStore = &dlsPickStore;
    g_cpStore = &cpStore;
    g_outfitStore = &outfitStore;
    g_lastDutyStore = &lastDutyStore;
    g_tmStore = &tmStore; // its Load runs inside TmInit (the
                          // defaults go on first, not at boot —
                          // see the Traffic Manager section)
    g_personsStore = &personsStore;
    g_docketStore = &docketStore;
    g_toolsStore = &toolsStore;
    g_calloutStore = &calloutStore;
    g_backupStore = &backupStore;
    g_pursuitStore = &pursuitStore;
    g_faceStore = &faceStore;
    dutyStore.Load();
    dlsPickStore.Load();
    cpStore.Load();
    outfitStore.Load();
    lastDutyStore.Load();
    personsStore.Load();
    docketStore.Load();
    toolsStore.Load();
    calloutStore.Load();
    backupStore.Load();
    pursuitStore.Load();
    faceStore.Load();
    RecSyncLog();
    if (g_core.onDuty) {
        // Duty never carries across a restart as active (LSPDFR
        // behavior): the game always spawns the civilian character, so
        // a persisted ON is an interrupted shift, not a live one. Land
        // OFF duty and persist the correction; the snapshot load below
        // arms the recovery restore exactly as for a persisted-off
        // interrupted shift.
        g_core.onDuty = false;
        g_core.bootDuty = 1;
        g_core.dirty = true;
    }
    CivSnapshot loaded;
    if (civStore.Load(loaded)) {
        g_civ = loaded;
        g_core.snapshotState = 1;
        // Valid snapshot while off duty = interrupted shift: restore on
        // the first tick with a live player, then invalidate. Boot duty
        // is always OFF at this point, so this covers both shapes.
        if (!g_core.onDuty) g_core.recoveryPending = true;
    } else if (g_core.snapshotState == 1) {
        g_core.snapshotState = 0; // persisted flag without a record
    }
    SelfTest test;
    uint32_t lastSaveCheck = 0;
    uint32_t lastHeartSave = 0;
    // Tick watchdog (mod-death-after-arrest instrument): register the
    // second cooperative script once. The capability gate is the
    // runtime's own MULTIPLE_SCRIPTS bit (v1.4.1 sets it); without it
    // the instrument is inert and the heartbeat file alone still
    // proves the main loop's liveness at its last save. The ring line
    // is the one-time proof the instrument is live in this session.
    if (!g_heartWatchdogStarted) {
        g_heartWatchdogStarted = true;
        if ((getScriptHookCapabilities() &
             SHV_NX_CAP_MULTIPLE_SCRIPTS) != 0) {
            g_heartWatchdogOk =
                scriptRegisterAdditionalThread(TickWatchdog);
        }
        StrBuf reg;
        reg.Add("tick watchdog: ");
        reg.Add(g_heartWatchdogOk ? "registered" : "unavailable");
        DlsRtLogPush(reg.buf);
    }
    for (;;) {
        // Tick heartbeat: the frame counter advances on every
        // iteration, including the pause-menu continue below, so a
        // frozen frame means this fiber stopped iterating.
        ++g_heartFrame;
        g_heartSection = kHeartLoopTop;
        // First act of the frame: pin the script GFX render id
        // to the main screen (see the pin's block above) so no
        // draw issued anywhere below can be stamped with the
        // phone's render target while the phone is up.
        g_heartSection = kHeartRenderPin;
        ScriptGfxRenderIdTick();
        g_heartDone = kHeartRenderPin;
        if (HUD::IS_PAUSE_MENU_ACTIVE()) {
            WAIT(100);
            continue;
        }
        // The play clock (Decision 2): played seconds for the
        // licence-consequence terms. The pause menu never
        // reaches this line, and the game timer itself freezes
        // across loads and the MP transition.
        PlayClockTick();
        // While LB is held, keep the phone controls away from the game:
        // D-pad Up is the phone button, and LB + Up is the menu combo —
        // the suppression has to be live in the frames before the Up
        // press lands, whether or not the menu is open yet. D-pad Up
        // without LB stays untouched and opens the phone as usual.
        if (CtrlDown(kCtrlLb)) {
            PAD::DISABLE_CONTROL_ACTION(0, kCtrlPhone, true);
            PAD::DISABLE_CONTROL_ACTION(2, kCtrlPhone, true);
            PAD::DISABLE_CONTROL_ACTION(0, kCtrlCellphoneUp, true);
            PAD::DISABLE_CONTROL_ACTION(2, kCtrlCellphoneUp, true);
        }
        // The welcome screen (first player tick after the boot
        // self-test, once per session): while it is up — and on
        // its dismiss frame and through the swallow tail — it
        // owns LSPDNX's input: this menu block is skipped
        // outright, and the helper gates (CtrlJust / StopPadJust
        // / StopHornJust + the two duration classifiers' terms)
        // consume the dismissing press everywhere else.
        g_heartSection = kHeartMenu;
        const bool welcomeGate = WelcomeTick(test.stage >= 4);
        if (welcomeGate) {
            // screen up or dismissing: no menu tick, no openers
        } else if (g_menu.open) {
            MenuTick();
            if (g_menu.open) DrawMenu();
        } else if (CtrlDown(kCtrlLb) && CtrlJust(kCtrlUp)) {
            // LB held + D-pad Up just pressed: the main menu's only
            // toggle. It opens on Tools — the main menu's senior
            // page since Radar + ALPR moved DLS under it (Scene
            // is one RB away) — whether or not a traffic stop is
            // active: the stop landing on the Pullover page that
            // this branch carried since 2026-10-18 is REMOVED
            // (StarkillerVv, 2026-10-19: "Pullover page should
            // not open anymore with lb+dpad up"). The Pullover
            // page's only opener is now the LB + D-pad Left
            // branch below; this chord behaves with a stop
            // exactly as it does without one.
            //
            // The Phase 0 RB + Y quick duty toggle is GONE
            // (Phase 4): it was test scaffolding, and a combo that
            // flips duty anywhere contradicts the locker-room rule
            // — duty changes at a duty point or nowhere. (The
            // SET_DUTY native stays; it is the subsystem bus, and
            // its gate is the same point test.)
            g_menu.open = true;
            g_menu.row = 0;
            g_menu.page = 13;
            MenuCaptureInput();
        } else if (StopActive() && CtrlDown(kCtrlLb) &&
                   CtrlJust(kCtrlLeft)) {
            // LB + D-pad Left: the Pullover menu's own opener
            // (section 28 — StarkillerVv 2026-10-19: "Lb+dpad
            // left is for pullover menu", the same order that
            // returned the Traffic Stop menu to D-pad Right).
            // The gate is the page's own context — a stop is
            // active (MenuPageInMenu(3) reads the same term, so
            // the page can never open into a family it would
            // lapse out of) — in any stop phase, driving
            // included: Follow / Mimic / Mark Position are
            // driving tools. The chord is read the main menu
            // combo's way (CtrlDown LB + CtrlJust Left, whose
            // G-11 group-0 term is the edge this port reports),
            // completing the bumper family: LB+Up = main menu,
            // LB+Left = Pullover, LB+Right = Backup. The press
            // fires nothing else on its way in: the DLS
            // stage/mute classifier's sample carries the LB
            // term (a bumper-held Left is never a stage tap or
            // a mute hold), and the Traffic Stop menu's opener
            // reads plain D-pad Right through StopPadJust,
            // which stands down while LB is held. This branch
            // is the page's SOLE opener: LB + Up's stop landing
            // was removed above (StarkillerVv, 2026-10-19), so
            // during a stop this chord alone opens the Pullover
            // page.
            g_menu.open = true;
            g_menu.row = 0;
            g_menu.page = 3; // Pullover
            MenuCaptureInput();
        } else if (g_core.onDuty && CtrlDown(kCtrlLb) &&
                   (PAD::IS_CONTROL_JUST_PRESSED(0, kCtrlRight) ||
                    PAD::IS_CONTROL_JUST_PRESSED(2, kCtrlRight) ||
                    PAD::IS_DISABLED_CONTROL_JUST_PRESSED(
                        0, kCtrlRight) ||
                    PAD::IS_DISABLED_CONTROL_JUST_PRESSED(
                        2, kCtrlRight))) {
            // LB + D-pad Right: the Backup menu's only opener
            // (BACKUP.md — an independent menu, never a main-menu
            // page). On duty only: backup answers officers. The
            // plain-Right contexts stand down while LB is held
            // (the StopPadJust / DoorLock / Callout-opener /
            // HeadlightTick LB terms), so this press fires
            // nothing else on its way in, and the LB + Up branch
            // above owns the other bumper combo outright. The
            // press read is the four-variant shape (both groups,
            // normal + disabled): on this port the on-foot D-pad
            // edge does not reliably report on group 2 alone
            // (section 21.8's conviction).
            g_menu.open = true;
            g_menu.row = 0;
            g_menu.page = 17; // Assist
            MenuCaptureInput();
        }
        g_heartDone = kHeartMenu;
        g_heartSection = kHeartStation;
        MrpdIplTick();
        StationAccessTick();
        StationBlipsTick();
        MrpdWantedTick();
        // Throttled drain (2026-10-25 lag fix): at most one
        // whole-log compose + SD write per kStationLogSaveMs.
        // The dirty flag stays set until the save actually
        // runs, so event bursts coalesce instead of saving on
        // every frame; session boundaries bypass the wait via
        // StationLogFlush.
        const uint32_t logNow = uint32_t(MISC::GET_GAME_TIMER());
        if (StationLogSaveDue(g_stationLogDirty, logNow,
                              g_stationLogLastSaveAt)) {
            g_stationLogDirty = false;
            g_stationLogLastSaveAt = logNow;
            SaveStationLog();
        }
        // Tick heartbeat file (mod-death instrument): its own 1 s
        // cadence, regardless of log dirtiness, so a frozen file
        // means the loop stopped — not that nothing was logged.
        if (int32_t(logNow - lastHeartSave) >= 1000) {
            lastHeartSave = logNow;
            HeartbeatSave(logNow);
        }
        // FEED-Q drain: at most one stacking feed line posts
        // per ~2 s (the queue lives inside Notify, core.cpp).
        FeedQueueTick();
        g_heartDone = kHeartStation;
        g_heartSection = kHeartDuty;
        DutyPhoneTick();
        // The recording prompt pair ("A Start Recording /
        // Y Turn On Action Replay") never posts while the mod
        // is loaded (StarkillerVv, 2026-11-14: "Just remove it
        // from the game when mod is loaded"): the selector's
        // replay-feed disable flag is re-asserted every frame
        // on the main tick path — car, on foot, menus open, any
        // DLS mode — gated only on a live player. The function
        // itself (dls_mem.cpp) keeps the null-retire behaviour:
        // a null global pointer retires the leg quietly after
        // one logged line. This call replaced the 32d63cf0
        // driving-context call inside DlsTick, whose gating
        // context was convicted as the reason the pair survived
        // (see docs/PHONE-DRAW-LEAK-REPORT.md); the D-pad Down
        // INPUT BLOCK in the car is a separate feature and is
        // unchanged.
        {
            Ped ped = 0;
            if (PlayerReady(ped)) ReplayPromptSuppress();
        }
        DutyTaxiHailTick(); // the taxi hail's on-duty suppression,
                         // beside the phone's (menu.cpp)
        DutyCarLockTick(); // the duty car's anti-theft door lock,
                         // managed on the same cadence (menu.cpp)
        DutyCarBlipTick(); // the duty car's map mark while the
                         // officer is on foot (blip variety N3)
        g_heartDone = kHeartDuty;
        g_heartSection = kHeartTools;
        CompuLiteTick(); // the shell: opener + open-state input/draw
                         // (after the phone suppression, so its
                         // D-pad Up read rides the disabled ids)
        ToolsTick();     // Radar + ALPR (after CompuLite: its
                         // shell state is one of the suspend terms)
        DoorLockTick();
        g_heartDone = kHeartTools;
        g_heartSection = kHeartDls;
        DlsMemTick();
        DlsTick();
        HeadlightTick();
        g_heartDone = kHeartDls;
        g_heartSection = kHeartPullover;
        PulloverTick();
        ChkTick();      // DUI Checkpoint: deploy poll + 500 ms
                        // supervision + prompt draw (after the
                        // pullover: the stop's state is fresh)
        g_heartDone = kHeartPullover;
        g_heartSection = kHeartCustody;
        CustodyTick();
        g_heartDone = kHeartCustody;
        g_heartSection = kHeartCallouts;
        CalloutsTick(); // dispatch offers + the active scene
                        // (after Custody: its claims are one of
                        // the scene's resolution paths)
        g_heartDone = kHeartCallouts;
        g_heartSection = kHeartPursuit;
        PursuitTick();  // the chase: 500 ms supervision + the
                        // panel (before Backup: the seam state
                        // it sets is fresh for the join tick)
        g_heartDone = kHeartPursuit;
        g_heartSection = kHeartBackup;
        BackupTick();   // units, partner, felony stop, K9,
                        // services + the pursuit seam (250 ms
                        // supervision; after Callouts: its scene
                        // peds are the assist rules' targets)
        g_heartDone = kHeartBackup;
        g_heartSection = kHeartGarage;
        GarageTick();
        DutyFlowTick();
        LockerSceneTick();
        GarageSceneTick();
        TrafficTick();
        g_heartDone = kHeartGarage;
        g_heartSection = kHeartApply;
        ApplyPendingAgency();
        ApplyPendingDuty();
        DutyStageTick();
        // Button icons (btnicons.cpp): the one texture-load
        // attempt rides the first tick with a live player; the
        // call latches its verdict, so this is a flag read on
        // every later frame. Every icon surface keys off
        // BtnIconsReady() — a failed attempt is a session in
        // text mode, nothing else changes.
        {
            Ped ped = 0;
            if (PlayerReady(ped)) BtnIconsEnsureLoaded();
        }
        if (g_core.recoveryPending && g_core.dutyStage == 0) {
            Ped ped = 0;
            if (PlayerReady(ped)) {
                g_core.recoveryPending = false;
                g_core.restoreBoot = true;
                g_core.dutyModel = g_civ.model;
                STREAMING::REQUEST_MODEL(g_core.dutyModel);
                g_core.dutyStage = 2;
                g_core.dutyDeadline = MISC::GET_GAME_TIMER() + 5000;
            }
        }
        if (g_core.onDuty && g_core.dutyStage == 0 &&
            PLAYER::GET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID()) > 0)
            PLAYER::SET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID(), 0, false);
        for (auto& p : g_core.personas)
            if (p.used && !p.ready && ENTITY::DOES_ENTITY_EXIST(p.ped))
                GeneratePersona(p);
        if (test.stage < 4) test.Step();
        if (g_dlsMem.diagDirty && g_testReportReady) {
            g_dlsMem.diagDirty = false;
            WriteSelfTestFile();
        }
        const uint32_t now = uint32_t(MISC::GET_GAME_TIMER());
        if (g_core.dirty && int32_t(now - lastSaveCheck) > 1000) {
            lastSaveCheck = now;
            dutyStore.Save();
        }
        g_heartDone = kHeartApply;
        // The corner hint (top-left control indications): every
        // prompt post this frame was recorded by CornerHintPost;
        // draw the winner once, after all ticks, then advance
        // the frame counter a stale record can never match.
        g_heartSection = kHeartDraw;
        CornerHintDraw();
        g_heartDone = kHeartDraw;
        ++g_frameNo;
        WAIT(0);
    }
}

const ShvNxPlugin kDescriptor = {sizeof(ShvNxPlugin), 1, 1, 1, "lspdnx",
                                 Initialize, Run};


extern "C" SHV_NX_API const ShvNxPlugin* shvPluginQuery() {
    return &kDescriptor;
}
