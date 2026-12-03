// LSPDNX — Duty: duty points + the duty state machine, station
// access/log/blips/MRPD/wanted, garages, and the Phase 4 duty
// flow with the locker + vehicle-selection scenes.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp and dls_mem.cpp (duty sections).
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "duty.h"
#include "doorlock.h"
#include "dls_mem.h"
#include "data_tables.h"
#include "dutyflow_tables.h"
// loadout_tables.h carries statics this TU does not use (kAgencyShort);
// -Werror is uniform across units, so silence that one diagnostic
// for this one include.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "loadout_tables.h"
#pragma GCC diagnostic pop
#include "uniform_tables.h"

// ---------- duty points (Phase 4: the LSPDFR duty flow) ----------------------
// Duty changes happen at a station's duty point and nowhere else —
// the locker-room flow replaces the Phase 1 30 m station gate
// outright. A point is not an area: the context is on foot, within
// kDutyPointRange horizontally of the point and on its floor (the
// |dz| tolerance is the duty flow's OWN 2.5 m floor spec — not
// DoorLock's same-floor tolerance, which is 1.6 m; MRPD's point sits
// inside the interior, so a 2D-only test would leak through the
// building's other floors). Points live in dutyflow_tables.h
// (kDutyPoints, kStations order; Downtown's is LSPDFR's hardcoded
// locker-room position).

// Nearest duty point on the player's floor, with its distance.
bool DutyPointStation(Ped ped, float maxDist, int32_t& stationOut,
                      float& distOut) {
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
    int32_t best = -1;
    float bestD = 3.4e38f;
    for (int32_t i = 0; i < 11; ++i) {
        const DutyPointDef& p = kDutyPoints[i];
        const float dz = pos.z - p.z;
        if (dz > kDutyPointFloor || dz < -kDutyPointFloor) continue;
        const float dx = pos.x - p.x, dy = pos.y - p.y;
        const float d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best < 0) return false;
    distOut = bestD > 0.0f ? __builtin_sqrtf(bestD) : 0.0f;
    stationOut = best;
    return distOut <= maxDist;
}
// The duty-point context, one shape for the prompt, the flow menu's
// lapse rule and the duty machine's own gate: a ready player, on
// foot (IS_PED_IN_ANY_VEHICLE — the port-correct primitive of
// section 21.8; GET_VEHICLE_PED_IS_IN stays sticky after exit),
// within maxDist of a point.
bool DutyPointContext(Ped ped, bool ready, float maxDist,
                      int32_t& stationOut) {
    if (!ready || !ped) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    float d = 0.0f;
    return DutyPointStation(ped, maxDist, stationOut, d);
}

// ---------- duty state machine ----------------------------------------------
// LSPDFR's flow: at the locker-room duty point -> go on duty
// (agency + loadout applied) -> on duty; go off duty restores the
// civilian character exactly. SET_PLAYER_MODEL is asynchronous,
// so both transitions stage through dutyStage and complete on a
// later tick once the model has loaded.

void FinishDutyOn() {
    Ped ped = 0;
    if (!PlayerReady(ped)) { g_core.dutyStage = 0; return; }
    PLAYER::SET_PLAYER_MODEL(PLAYER::PLAYER_ID(), g_core.dutyModel);
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_core.dutyModel);
    ped = PLAYER::PLAYER_PED_ID(); // re-fetch: the ped is recreated
    PED::SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
    // The default variation is the reset; the restored uniform
    // selection (the original LSPDNX's, 2026-10-19) layers on
    // top of it: the Top (JBIB) variation always — the original
    // duty path's own variation — and the creator's sliders
    // once they have been dialled this session.
    ApplyCharLook(ped);
    const InventoryDef& inv = kInventories[ResolveInventory(
        DutyLoadoutAgency(), g_core.loadoutIdx)];
    for (int i = 0; i < inv.weaponCount; ++i) {
        const InvWeaponDef& w = inv.weapons[i];
        WEAPON::GIVE_WEAPON_TO_PED(ped, w.weapon, w.ammo, false, false);
        for (int c = 0; c < w.compCount; ++c)
            WEAPON::GIVE_WEAPON_COMPONENT_TO_PED(ped, w.weapon,
                                                 int32_t(w.comp[c]));
    }
    if (inv.stunWeapon)
        WEAPON::GIVE_WEAPON_TO_PED(ped, inv.stunWeapon, 100, false, false);
    ENTITY::SET_ENTITY_HEALTH(ped, ENTITY::GET_ENTITY_MAX_HEALTH(ped), 0);
    PED::SET_PED_ARMOUR(ped, inv.armor > 0 ? inv.armor : 100);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, int32_t(kRelGroupCop));
    PLAYER::SET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID(), 0, false);
    PLAYER::SET_MAX_WANTED_LEVEL(0);
    PLAYER::SET_POLICE_IGNORE_PLAYER(PLAYER::PLAYER_ID(), true);
    StrBuf msg;
    msg.Add("LSPDNX: On duty - ");
    msg.Add(kAgencyShort[g_core.agency]);
    msg.Add(" @ ");
    msg.Add(kStations[g_core.station].name);
    Notify(msg.buf);
    PushEvent(LxApi::EV_ON_DUTY_CHANGED, 1, g_core.agency);
    // The look actually worn is now fixed for this shift:
    // record it as the Last Duty Outfit (LXP13) before the
    // stage closes.
    LastDutyCapture();
    g_core.dutyStage = 0;
    g_core.dirty = true;
}

void FinishRestore() {
    Ped ped = 0;
    if (!PlayerReady(ped)) { g_core.dutyStage = 0; return; }
    PLAYER::SET_PLAYER_MODEL(PLAYER::PLAYER_ID(), g_civ.model);
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_civ.model);
    ped = PLAYER::PLAYER_PED_ID(); // re-fetch after the model swap
    WEAPON::REMOVE_ALL_PED_WEAPONS(ped, false);
    for (int i = 0; i < g_civ.weaponCount; ++i)
        WEAPON::GIVE_WEAPON_TO_PED(ped, g_civ.weaponHash[i],
                                   g_civ.weaponAmmo[i], false, false);
    for (int c = 0; c < kSnapComps; ++c)
        PED::SET_PED_COMPONENT_VARIATION(ped, c, g_civ.comp[c][0],
                                         g_civ.comp[c][1], g_civ.comp[c][2]);
    for (int a = 0; a < kSnapProps; ++a) {
        if (g_civ.prop[a][0] >= 0)
            PED::SET_PED_PROP_INDEX(ped, a, g_civ.prop[a][0],
                                    g_civ.prop[a][1], false);
        else
            PED::CLEAR_PED_PROP(ped, a);
    }
    // The paired face goes back on the restored civilian
    // (EUP Stage 2): token-gated, freemode-only — see
    // RestoreFaceApply.
    RestoreFaceApply(ped);
    // The captured max goes back BEFORE health (AUDIT-G F-G1):
    // SET_ENTITY_HEALTH clamps against the ped's current max, so
    // restoring health first would cap it at the duty model's
    // default when the civilian's max was higher. Guarded on > 0:
    // ParseSnapshot validates only the model, so a zero w3 (a
    // zero-padded / legacy record) can reach here, and setting a
    // max of 0 would be worse than leaving the model's default.
    if (g_civ.maxHealth > 0)
        ENTITY::SET_ENTITY_MAX_HEALTH(ped, g_civ.maxHealth);
    ENTITY::SET_ENTITY_HEALTH(ped, g_civ.health, 0);
    PED::SET_PED_ARMOUR(ped, g_civ.armour);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, int32_t(kRelGroupPlayer));
    PLAYER::SET_MAX_WANTED_LEVEL(5);
    PLAYER::SET_POLICE_IGNORE_PLAYER(PLAYER::PLAYER_ID(), false);
    // Snapshot consumed: invalidate so a later boot does not re-restore.
    g_civ.valid = false;
    if (g_civStore) g_civStore->Invalidate();
    if (g_faceStore) g_faceStore->Invalidate();
    g_core.snapshotState = 2;
    PushEvent(LxApi::EV_SNAPSHOT_RESTORED, 1, g_core.restoreBoot ? 1 : 0);
    if (g_core.restoreBoot) {
        Notify("LSPDNX: Interrupted shift - civilian restored");
    } else {
        g_core.onDuty = false;
        PushEvent(LxApi::EV_ON_DUTY_CHANGED, 0, g_core.agency);
        Notify("LSPDNX: Off duty - civilian restored");
    }
    g_core.presetModel = 0; // the locker pick dies with the shift
    g_core.presetIdx = -1;
    g_core.loadoutAgency = -1; // and the inventory pick with it
                               // (AUDIT-G F-G7): a later duty-on
                               // that skips the locker must resolve
                               // the standing agency's list, never
                               // this shift's cross-agency pick
    g_core.restoreBoot = false;
    g_core.dutyStage = 0;
    g_core.dirty = true;
}

void FinishDutyOffFallback() {
    // No valid snapshot (edge case): clear duty state only.
    Ped ped = 0;
    if (PlayerReady(ped)) {
        PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, int32_t(kRelGroupPlayer));
        PLAYER::SET_MAX_WANTED_LEVEL(5);
        PLAYER::SET_POLICE_IGNORE_PLAYER(PLAYER::PLAYER_ID(), false);
    }
    g_core.onDuty = false;
    g_core.presetModel = 0;
    g_core.presetIdx = -1;
    g_core.loadoutAgency = -1; // AUDIT-G F-G7, as in FinishRestore
    PushEvent(LxApi::EV_ON_DUTY_CHANGED, 0, g_core.agency);
    Notify("LSPDNX: Off duty");
    g_core.dirty = true;
}

// ---------- agency follows the outfit (StarkillerVv, 2026-11-01) ----------
// His ruling: "Should be associated with the outfit u take."
// The agency selection is owned by the outfit worn for the
// shift — there is no in-game agency selection surface (the
// locker's Agency row died in an older rework; the only other
// writer is the API's SET_AGENCY, exercised by the boot
// self-test and restored away). A stale persisted selection
// (his save carried an explicit SAHP) therefore can never
// outrank the worn outfit again: LockerConfirm commits the
// selection from the outfit it commits, and BeginDutyOn
// resolves the shift's agency from the outfit being worn and
// persists THAT as the selection.
//
// The uniform -> agency map (kAgencies indices), derived
// from two in-tree tables that agree on every model: the
// inverse of kCharMap (uniform_tables.h — the creator's
// agency x gender map: LSPD / LSSD / SAHP / SAPR / FIB /
// SWAT) converted into kAgencies indices (SAPR 3 -> 15,
// FIB 4 -> 11, SWAT 5 -> 6 — kCharPresets' SWAT-model
// characters carry home agency 6, NOOSE), cross-checked
// against kCharPresets' per-model home agencies.
static const int32_t kUniformAgency[kUniformCount] = {
    0,  // Cop Male — LSPD
    0,  // Cop Female — LSPD
    2,  // Highway — SAHP
    1,  // Sheriff — LSSD
    1,  // Sheriff Female — LSSD
    11, // FIB Agent — FIB
    6,  // SWAT — NOOSE
    15, // Ranger — SAPR
    15, // Ranger Female — SAPR
};
int32_t UniformAgency(int32_t uniform) {
    if (uniform < 0 || uniform >= kUniformCount) return -1;
    return kUniformAgency[uniform];
}
// The uniform index a model belongs to (-1 = not a uniform
// model). kUniforms models are unique across the table.
int32_t UniformIndexForModel(uint32_t model) {
    if (model == 0) return -1;
    for (int32_t i = 0; i < kUniformCount; ++i)
        if (kUniforms[i].model == model) return i;
    return -1;
}
// Write the agency selection from an outfit application:
// the same fields ApplyPendingAgency writes (agency /
// selAgency / agencyExplicit), persisted through the same
// dirty channel, with the same agency-changed event when
// the selection actually moves. Deliberately NOT copied
// from ApplyPendingAgency: its presetModel / presetIdx /
// loadoutAgency resets and its loadoutIdx clamp — those
// orphan a pick when an abstract agency selection changes,
// but here the outfit pick IS the cause of the write (at
// LockerConfirm it was set one breath earlier by the same
// commit; at BeginDutyOn the loadout index is indexed in
// DutyLoadoutAgency's list, not the shift agency's).
void OutfitAgencySelect(int32_t a) {
    const bool changed = !g_core.agencyExplicit ||
                         g_core.selAgency != a || g_core.agency != a;
    g_core.agency = a;
    g_core.selAgency = a;
    g_core.agencyExplicit = true;
    if (changed) PushEvent(LxApi::EV_AGENCY_CHANGED, a, 1);
    g_core.dirty = true;
}

void BeginDutyOn(Ped ped) {
    int32_t st = 0;
    if (!DutyPointContext(ped, true, kDutyPointRange, st)) {
        Notify("LSPDNX: Change duty at a station locker room");
        return;
    }
    g_core.station = st;
    // The shift's agency is the worn outfit's agency (the
    // enforcement point of the ruling above): a uniform
    // outfit (presetModel, BeginDutyOn's own precedence for
    // the duty model below) resolves through the uniform
    // map; a Default outfit is the resolved loadout's own
    // ped, so a loadout pick in flight owns it through its
    // agency. With no outfit evidence this shift (no locker
    // pick in flight at all), the legacy resolution stands —
    // explicit selection, else the station's agency. An
    // outfit-resolved agency is persisted as the selection,
    // so a stale selAgency can never outrank the worn
    // outfit at a later duty-on either.
    int32_t outfitAgency = -1;
    if (g_core.presetModel != 0) {
        const int32_t u = UniformIndexForModel(g_core.presetModel);
        if (u >= 0) outfitAgency = UniformAgency(u);
    }
    if (outfitAgency < 0 && g_core.loadoutAgency >= 0)
        outfitAgency = g_core.loadoutAgency;
    const int32_t agency =
        outfitAgency >= 0
            ? outfitAgency
            : g_core.agencyExplicit ? g_core.selAgency
                                    : kStations[st].agency;
    g_core.agency = agency;
    if (outfitAgency >= 0) OutfitAgencySelect(agency);
    const int32_t la = DutyLoadoutAgency();
    if (g_core.loadoutIdx < 0 ||
        g_core.loadoutIdx >= kAgencyLoadouts[la].count)
        g_core.loadoutIdx = 0;
    // Snapshot FIRST, persisted before any loadout change is applied.
    // The locker scene already captured + saved it at open (and
    // staged the preview on the player ped): re-capturing here
    // would snapshot the PREVIEW character as the civilian.
    if (g_core.lockerSnapHeld) {
        // The locker-open capture already paired the face with
        // this snapshot (LockerOpen) — nothing re-captures here.
        g_core.lockerSnapHeld = false;
    } else {
        CaptureSnapshot(ped, g_civ);
        // Face pairing (EUP Stage 2): CaptureFace stamps
        // g_civ.faceToken BEFORE the snapshot serializes, and
        // the face record saves first — a present face that
        // fails to save refuses the shift exactly like a
        // snapshot save failure; an absent face's failure is
        // log-only (SaveCapturedFace).
        const bool facePresent = CaptureFace(ped, g_civ);
        if (!SaveCapturedFace(facePresent)) {
            g_civ.valid = false;
            Notify("LSPDNX: Civilian snapshot failed to save - duty not started");
            return;
        }
        if (!g_civStore || !g_civStore->Save(g_civ)) {
            g_civ.valid = false;
            Notify("LSPDNX: Civilian snapshot failed to save - duty not started");
            return;
        }
    }
    g_core.snapshotState = 1;
    PushEvent(LxApi::EV_SNAPSHOT_SAVED, g_civ.weaponCount, int32_t(g_civ.model));
    g_core.onDuty = true;
    g_core.dirty = true;
    const LoadoutDef& lo = kAgencyLoadouts[la].items[g_core.loadoutIdx];
    g_core.dutyModel = lo.pedCount > 0 ? lo.peds[0].model : 0x705E61F2u;
    // The locker's uniform pick wins the model (the loadout
    // still supplies the inventory below, via loadoutIdx).
    if (g_core.presetModel != 0) g_core.dutyModel = g_core.presetModel;
    STREAMING::REQUEST_MODEL(g_core.dutyModel);
    g_core.dutyStage = 1;
    g_core.dutyDeadline = MISC::GET_GAME_TIMER() + 5000;
}

void BeginDutyOff(Ped ped) {
    int32_t st = 0;
    if (!DutyPointContext(ped, true, kDutyPointRange, st)) {
        Notify("LSPDNX: Change duty at a station locker room");
        return;
    }
    g_core.station = st;
    if (g_civ.valid) {
        g_core.restoreBoot = false;
        g_core.dutyModel = g_civ.model;
        STREAMING::REQUEST_MODEL(g_core.dutyModel);
        g_core.dutyStage = 2;
        g_core.dutyDeadline = MISC::GET_GAME_TIMER() + 5000;
    } else {
        FinishDutyOffFallback();
    }
}

void DutyStageTick() {
    if (g_core.dutyStage == 0) return;
    if (!STREAMING::HAS_MODEL_LOADED(g_core.dutyModel)) {
        if (MISC::GET_GAME_TIMER() < g_core.dutyDeadline) return;
        // Model never loaded: abort the transition, keep state safe.
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_core.dutyModel);
        if (g_core.dutyStage == 1) {
            g_core.onDuty = false;
            Notify("LSPDNX: Duty model failed to load - shift not started");
        } else {
            Notify("LSPDNX: Restore model failed to load - snapshot kept");
        }
        g_core.dutyStage = 0;
        g_core.dirty = true;
        return;
    }
    if (g_core.dutyStage == 1) FinishDutyOn();
    else FinishRestore();
}

void ApplyPendingDuty() {
    if (g_core.pendingDuty < 0) return;
    const bool on = g_core.pendingDuty != 0;
    g_core.pendingDuty = -1;
    if (on == g_core.onDuty) return;
    if (g_core.dutyStage != 0) return; // model swap mid-flight; drop
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    if (on) BeginDutyOn(ped);
    else BeginDutyOff(ped);
    // A duty transition is a session boundary: the lines it
    // just produced are durable in stations.txt now, not at
    // the throttled drain's next interval.
    StationLogFlush();
}

void ApplyPendingAgency() {
    if (g_core.pendingAgency < 0) return;
    const int32_t a = g_core.pendingAgency;
    g_core.pendingAgency = -1;
    if (g_core.onDuty) return; // selection is an off-duty action
    g_core.agency = a;
    g_core.selAgency = a;
    g_core.agencyExplicit = true;
    g_core.presetModel = 0; // a character pick belongs to its agency
    g_core.presetIdx = -1;
    g_core.loadoutAgency = -1; // and an inventory pick to its own
    if (g_core.loadoutIdx < 0 ||
        g_core.loadoutIdx >= kAgencyLoadouts[a].count)
        g_core.loadoutIdx = 0;
    PushEvent(LxApi::EV_AGENCY_CHANGED, a, 1);
    g_core.dirty = true;
}

// G-D2 (2026-11-14): the generation counter — incremented
// once per GeneratePersona call, never reused within the
// session. PersonaSeedMix folds it into the seed, which is
// what guarantees two peds of the same model first seen at
// the same spot still get different identities. Generation
// itself runs exactly once per persona record (the core tick
// only generates !ready records, and PersonaEnsureSlot never
// re-derives a slotted ped — reclamation only takes slots
// whose ped no longer exists), so a ped who has a persona
// keeps his seed for the whole session.
uint32_t g_personaGenCounter = 0;

// The impairment derivation (extended scan X-1): the
// shipped stop distribution, factored pure so generation
// rolls it once and the boot self-test can pin its edges.
// a in [0,100): >= 85 over the limit (8 + overDraw, the
// 0.08–0.15 band), >= 70 under it (3 + underDraw, the
// 0.03–0.07 band), else sober; drugs an independent 20%.
void PersonaImpairFromRolls(int32_t a, int32_t overDraw,
                            int32_t underDraw, int32_t drugDraw,
                            int32_t& bac, int32_t& drugs) {
    bac = 0;
    if (a >= 85) bac = 8 + overDraw;
    else if (a >= 70) bac = 3 + underDraw;
    drugs = drugDraw < 20 ? 1 : 0;
}

// Fail-to-provide (Traffic Policer ini FailToProvideChance
// = 15, Breathalyzer.cs: the roll sits ahead of every level
// branch, so sober drivers refuse too, and the -1 reading
// is cached per ped — a permanent trait, rolled here once
// at generation like TP's cache makes it).
bool PersonaImpairRefuses(int32_t refuseDraw) {
    return refuseDraw < 15;
}

// Deterministic persona generation — runs on the core tick because it
// needs entity natives; handlers only reserve the record.
void GeneratePersona(PersonaRec& p) {
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(p.ped, true);
    int h = RoundToInt(pos.x) + RoundToInt(pos.y);
    if (h < 0) h = -h;
    // G-D2: the seed is per-PERSON, not per-place — the
    // position sum is mixed with the ped's model hash and
    // the generation counter (PersonaSeedMix). Every field
    // below derives from the mixed seed with the shipped
    // residue formulas, and firstIdx / lastIdx are read off
    // the seed exactly as RecPersonName reads them, so the
    // pool record and the durable record can never disagree
    // about who this seed is.
    const uint32_t seed =
        PersonaSeedMix(uint32_t(h),
                       uint32_t(ENTITY::GET_ENTITY_MODEL(p.ped)),
                       ++g_personaGenCounter);
    p.seed = seed;
    p.gender = PED::IS_PED_MALE(p.ped) ? 0 : 1;
    p.firstIdx = int32_t(seed % 100u);
    p.lastIdx = int32_t((seed / 100u) % 100u);
    p.license = (seed % 5u) == 0 ? 4 : (seed % 9u) == 0 ? 2 : 3; // Suspended/Expired/Valid
    p.wanted = (seed % 11u) == 0 ? 1 : 0;
    // The firearm traits, in this same one pass (the
    // 2026-10-30 design addition): seed-derived beside the
    // traits above — carrying from the carry residue, the
    // licence from the wanted residue (a normal carrier
    // always has a valid licence; the unlicensed carrier is
    // the criminal side). The durable overlay below does not
    // carry them: the seed is the record's key, so the traits
    // re-derive identically at every sighting.
    p.carries = PersonaSeedCarries(p.seed) ? 1 : 0;
    p.firearmLicensed = PersonaSeedFirearmLicensed(p.seed) ? 1 : 0;
    // Contraband (extended scan X-6): seed-derived in the
    // same pass, the carry rate's class — the Questions
    // page's over-denial truth and the search rolls' seed.
    p.contraband = PersonaSeedContraband(p.seed);
    // Impairment (extended scan X-1): rolled ONCE here, from
    // the shipped stop distribution, and never again — the
    // stop, the contact, the checkpoint and the callouts all
    // read the persona's levels, so the same driver can no
    // longer blow 0.00 at one stop and 0.14 at the next.
    // Fails sober without the RNG probe, as the old per-stop
    // roll did.
    p.impairBac = 0;
    p.impairDrugs = 0;
    p.impairRefuses = 0;
    if (g_sn.randomInt) {
        int32_t bac = 0, drugs = 0;
        PersonaImpairFromRolls(
            MISC::GET_RANDOM_INT_IN_RANGE(0, 100),
            MISC::GET_RANDOM_INT_IN_RANGE(0, 8),
            MISC::GET_RANDOM_INT_IN_RANGE(0, 5),
            MISC::GET_RANDOM_INT_IN_RANGE(0, 100), bac, drugs);
        p.impairBac = bac;
        p.impairDrugs = drugs;
        // Fail-to-provide, the fifth draw of the same pass
        // (TP's 15%, every driver, any level).
        p.impairRefuses =
            PersonaImpairRefuses(
                MISC::GET_RANDOM_INT_IN_RANGE(0, 100))
                ? 1
                : 0;
    }
    // Records & Court: a durable record for this seed (a court
    // suspension, a citation history...) OVERRIDES the generated
    // values — the record store is the person's history and
    // generation is only the first sighting (records section).
    RecOverlayPersona(p);
    p.ready = true;
    g_core.dirty = true;
    PushEvent(LxApi::EV_PERSONA_CREATED, p.ped, int32_t(&p - g_core.personas));
}

// The write-path ensure (extended scan X-4): ensure AND
// generate, synchronously. PersonaEnsureSlot only reserves
// (generation is deferred to the core tick), so a writer
// that ensured and read in the same call wrote to a record
// that did not exist yet — first-contact callout flees took
// no wanted write at all, and custody's seed link could
// silently never land. Tick-context writers use this form;
// read paths and the API handlers keep the lazy one. -1 is
// a GENUINE failure (pool full and nothing reclaimable, or
// the ped no longer exists): callers that refuse on it log
// the reason. Generation is the shipped one (GeneratePersona
// above, G-D2 mix included) — no second generator exists.
int32_t PersonaEnsureGenerated(int32_t ped) {
    const int32_t slot = PersonaEnsureSlot(ped);
    if (slot < 0) return -1;
    PersonaRec& p = g_core.personas[slot];
    if (!p.used || p.ped != ped) return -1;
    if (!p.ready) {
        if (!ENTITY::DOES_ENTITY_EXIST(p.ped)) return -1;
        GeneratePersona(p);
        if (!p.ready) return -1;
    }
    return slot;
}

// The impairment setter (extended scan X-1): force a ped's
// alcohol / drug levels on his persona — the DUI
// checkpoint's seeding and the DUI callout variants author
// their drivers through here, Traffic Policer's
// SetPedAlcoholLevel shape. Ensure-generates first, so the
// forced values land on a real record or not at all.
bool PersonaForceImpairment(int32_t ped, int32_t bac,
                            bool drugs) {
    const int32_t slot = PersonaEnsureGenerated(ped);
    if (slot < 0) return false;
    PersonaRec& p = g_core.personas[slot];
    if (!p.used || !p.ready || p.ped != ped) return false;
    p.impairBac = bac;
    p.impairDrugs = drugs ? 1 : 0;
    g_core.dirty = true;
    return true;
}

// ---------- station access log ----------------------------------------------
// Station outcomes are only known when the player visits each station,
// long after the boot self-test file is written, so station access keeps
// its own live log in the settings folder: stations.txt is rewritten
// from state on every station event (SaveStationLog, in the
// station-access section below).
bool g_stationLogDirty = false;
// Save throttle (the 2026-10-25 DLS lag fix): composing and
// writing the whole log costs a full ~15-section compose plus
// an SD write, so the Run() drain saves at most once per
// kStationLogSaveMs and bursts coalesce — the dirty flag stays
// set until a save actually happens, so nothing is lost, only
// deferred (at most one interval). Session boundaries that
// need the log durable NOW call StationLogFlush, which saves
// immediately and re-arms the throttle from the flush.
constexpr int32_t kStationLogSaveMs = 1000;
uint32_t g_stationLogLastSaveAt = uint32_t(-kStationLogSaveMs);
bool StationLogSaveDue(bool dirty, uint32_t now,
                       uint32_t lastSaveAt) {
    return dirty &&
           int32_t(now - lastSaveAt) >= kStationLogSaveMs;
}

// DLS locate outcome for stations.txt: the memory backend lives
// far below this log's writer, so the scan publishes its result
// into this plain snapshot as it goes (stations.txt then proves
// the boot improvement numerically — see LogDlsScan).
DlsScanLog g_dlsScanLog;

// The applied DLS stage's field counts for stations.txt (the
// DlsScanLog pattern): the DLS memory backend publishes the
// APPLIED stage's mode counts on every successful apply, so a
// hardware log proves which of the loaded config's fields went
// live — the v22 contract's fields counted the way the existing
// ones are (the editor's load-summary idiom, mod-side). Cleared
// whenever no stage is written (default-held / released).
DlsStageLog g_dlsStageLog;

// Traffic Manager state for stations.txt: the TM section lives
// far below the log writer, so it publishes its outcomes into
// this snapshot as they happen (the DlsScanLog pattern) and
// SaveStationLog prints them as the file's Traffic Manager
// section.
TmLogState g_tmLog;

// Records & Court state for stations.txt: the CompuLite records
// layer publishes its docket counts here as they change (the
// TmLogState pattern) and SaveStationLog prints them as the
// file's Records line.
RecLogState g_recLog;

// Radar + ALPR state for stations.txt (same publish pattern):
// session counters the Tools tick maintains; SaveStationLog
// prints them as the file's Tools line.
// Callouts session counters (published by the Callouts section;
// the lifetime responded count itself persists in the callouts
// store, LXP10 — this is the stations.txt summary only).
CalloutLogState g_calloutLog;
// Pursuit session counters (published by the Pursuit section;
// lifetime stats persist in the pursuit store, LXP12).
PursuitLogState g_pursuitLog;
ToolsLogState g_toolsLog;

// Welcome screen events for stations.txt (published by the
// Welcome section at the bottom of the file, the TmLogState
// pattern): the show, the dismiss and its cause, the gate lift
// and how long the swallow tail held — and, if the tail's hard
// failsafe ever has to fire, the census id that was still
// reading down. One boot's file convicts the branch.
WelcomeLogState g_welcomeLog;

// ---------- MRPD interior ---------------------------------------------------
// Mission Row's full interior (locker room, cells, back rooms) lives in
// the heist police-station IPL, which is part of the MP changeset: single
// player never mounts it, so REQUEST_IPL alone can never stream the
// interior. The old standalone mods hit the same wall and solved it
// by entering the MP map mode once at boot; the plugin does the same
// from inside, with DLC::ON_ENTER_MP() before the first IPL request.
//
// ON_ENTER_MP triggers the game's MP transition — roughly a 10 s freeze
// with the loading circle and an "entering online" notice. That is the
// healthy signature of the call (hardware-verified for the standalone mods),
// not a hang, and it is one-shot per session. The IPL request only fires
// on a later tick, once the transition has had its frame. After the
// changeset is mounted the IPL streams normally: request it once the
// player ped exists, keep it for the whole session (never removed), and
// re-request it if it ever drops while the player is near the Downtown
// Police Station (kStations[4], "downtownInterior").

constexpr const char* kMrpdIpl = "hei_dt1_19_interior_0_heist_police_dlc_milo";
// Name-form fallback (same pattern as the sheriff stations below): if
// the primary name has not activated ~5 s after the request, also
// request the trailing-underscore form. Never requested when the
// primary is already active.
constexpr const char* kMrpdIplAlt =
    "hei_dt1_19_interior_0_heist_police_dlc_milo_";
constexpr uint64_t kOnEnterMpHash = 0xfa1496e29f396739ULL; // DLC::ON_ENTER_MP
constexpr uint64_t kIsIplActiveHash = 0x8dd54478cfa35f08ULL;
bool g_mrpdIplRequested = false;
bool g_mrpdIplAltRequested = false;
int32_t g_mrpdIplRequestedAt = 0; // game timer of the primary request
int32_t g_mrpdIplForm = 0; // 0 = none active, 1 = primary, 2 = underscore
bool g_mrpdMpEntered = false; // one-shot session flag: step attempted
bool g_mrpdMpRan = false;     // self-test record: ON_ENTER_MP actually ran

void MrpdIplTick() {
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    if (!g_mrpdMpEntered) {
        // MP maps first: without the changeset the heist IPL is not in
        // the streamer's world at all. If the native is unavailable,
        // skip the step gracefully and still try the IPL below.
        g_mrpdMpEntered = true;
        if (nativeIsAvailable(kOnEnterMpHash)) {
            DLC::ON_ENTER_MP();
            g_mrpdMpRan = getNativeCallStatus() == NativeCall_Ok;
        }
        return; // first REQUEST_IPL happens on a later tick
    }
    if (!g_mrpdIplRequested) {
        STREAMING::REQUEST_IPL(kMrpdIpl);
        g_mrpdIplRequested = true;
        g_mrpdIplRequestedAt = MISC::GET_GAME_TIMER();
        return;
    }
    // Track which name form the streamer accepted.
    if (g_mrpdIplForm == 0) {
        if (STREAMING::IS_IPL_ACTIVE(kMrpdIpl)) {
            g_mrpdIplForm = 1;
            g_stationLogDirty = true;
        } else if (g_mrpdIplAltRequested &&
                   nativeIsAvailable(kIsIplActiveHash) &&
                   STREAMING::IS_IPL_ACTIVE(kMrpdIplAlt)) {
            g_mrpdIplForm = 2;
            g_stationLogDirty = true;
        }
    }
    // Fallback: ~5 s with no activation, also request the underscore
    // form (one-shot; the primary may still win the race, which the
    // form tracking above records either way).
    if (g_mrpdIplForm == 0 && !g_mrpdIplAltRequested &&
        MISC::GET_GAME_TIMER() - g_mrpdIplRequestedAt >= 5000) {
        STREAMING::REQUEST_IPL(kMrpdIplAlt);
        g_mrpdIplAltRequested = true;
        g_stationLogDirty = true;
        return;
    }
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
    const float dx = pos.x - kStations[4].x, dy = pos.y - kStations[4].y;
    if (dx * dx + dy * dy <= 300.0f * 300.0f && g_mrpdIplForm == 0 &&
        !STREAMING::IS_IPL_ACTIVE(kMrpdIpl) &&
        !(g_mrpdIplAltRequested && nativeIsAvailable(kIsIplActiveHash) &&
          STREAMING::IS_IPL_ACTIVE(kMrpdIplAlt))) {
        STREAMING::REQUEST_IPL(kMrpdIpl);
        if (g_mrpdIplAltRequested) STREAMING::REQUEST_IPL(kMrpdIplAlt);
    }
}

// ---------- station access: Sandy + Paleto sheriff, MRPD doors -------------
// Recipe from StarkillerVv's own OAI source (oai/interiors.sc:
// OAI_SandySheriffOffice / OAI_PaletoSheriffOffice /
// OAI_PoliceStationRooms), reimplemented in the plugin's idiom: one
// proximity trigger per station, once per session, then the station
// stays open — no unload / re-cap branches (LSPDNX keeps stations
// open once opened). Both sheriff offices sit under a "cap" IPL in the
// stock game: remove the cap, request the interior IPL, run OAI's
// interior sequence (pin + activate + un-disable + un-cap) once the
// interior instance is valid at the office coords. The offices'
// doors are deliberately NOT unlocked here (StarkillerVv,
// 2026-10-17): door state at the sheriff stations belongs to the
// DoorLock subsystem below, under its default-unlocked policy.
// OAI requests its short alias names ("v_sheriff" / "v_sheriff2");
// the full milo names are the
// primary request here, with a self-healing fallback chain — full
// name, trailing-underscore form, then the OAI alias — because port
// precedent is mixed on which form the streamer accepts. (The MP
// changeset these interiors need is already mounted: the boot
// ON_ENTER_MP step in MrpdIplTick precedes every station request.)
// The MRPD bonus replicates OAI_PoliceStationRooms: two lobby doors
// unlocked via SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE, the native the
// OAI helper wraps (by-hash 0x82ef7f252a48dc41 in oai/natives.sc).
//
// Every native below was verified in Bap's include/natives.h (hashes
// in the constants), and every call is additionally guarded by a
// one-time nativeIsAvailable probe: a native the runtime does not
// register skips its step silently and is counted in stations.txt
// instead of breaking the tick. (SET_INTERIOR_ACTIVE, absent from the
// original-era headers, IS present in the C++ SDK: STREAMING
// namespace, hash 0x28a0a1eb9d59910d.)

constexpr uint64_t kHashRequestIpl = 0x13a763a67ba2a95bULL;
constexpr uint64_t kHashRemoveIpl = 0x9d2accf306f3a0c5ULL;
constexpr uint64_t kHashIsIplActiveSt = 0x8dd54478cfa35f08ULL;
constexpr uint64_t kHashGetInteriorAtCoords = 0xa0f62c1038208492ULL;
constexpr uint64_t kHashIsValidInterior = 0xbcc73b466e2b2350ULL;
constexpr uint64_t kHashIsInteriorDisabled = 0xb45cdd8a96e17099ULL;
constexpr uint64_t kHashIsInteriorCapped = 0xa7e703fa558cb0a2ULL;
constexpr uint64_t kHashPinInterior = 0x62eb051f5ed6dd41ULL;
constexpr uint64_t kHashSetInteriorActive = 0x28a0a1eb9d59910dULL;
constexpr uint64_t kHashDisableInterior = 0x219e451df8882834ULL;
constexpr uint64_t kHashCapInterior = 0x1bca778ece172164ULL;
constexpr uint64_t kHashSetLockedUnstreamedDoor = 0x82ef7f252a48dc41ULL;
constexpr float kStationTrigger = 300.0f; // OAI's VDIST radius

struct StationNatives {
    bool probed = false;
    bool requestIpl = false, removeIpl = false, isIplActive = false;
    bool getInterior = false, isValidInterior = false;
    bool isDisabled = false, isCapped = false;
    bool pinInterior = false, setInteriorActive = false;
    bool disableInterior = false, capInterior = false;
    bool unstreamedDoor = false;
};
StationNatives g_stNatives;

void ProbeStationNatives() {
    StationNatives& n = g_stNatives;
    if (n.probed) return;
    n.probed = true;
    n.requestIpl = nativeIsAvailable(kHashRequestIpl);
    n.removeIpl = nativeIsAvailable(kHashRemoveIpl);
    n.isIplActive = nativeIsAvailable(kHashIsIplActiveSt);
    n.getInterior = nativeIsAvailable(kHashGetInteriorAtCoords);
    n.isValidInterior = nativeIsAvailable(kHashIsValidInterior);
    n.isDisabled = nativeIsAvailable(kHashIsInteriorDisabled);
    n.isCapped = nativeIsAvailable(kHashIsInteriorCapped);
    n.pinInterior = nativeIsAvailable(kHashPinInterior);
    n.setInteriorActive = nativeIsAvailable(kHashSetInteriorActive);
    n.disableInterior = nativeIsAvailable(kHashDisableInterior);
    n.capInterior = nativeIsAvailable(kHashCapInterior);
    n.unstreamedDoor = nativeIsAvailable(kHashSetLockedUnstreamedDoor);
}

// The SDK Vector3 has interleaved padding fields; build it by member.
Vector3 MakeVec(float x, float y, float z) {
    Vector3 v{};
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}
float Dist3Sq(const Vector3& p, float x, float y, float z) {
    const float dx = p.x - x, dy = p.y - y, dz = p.z - z;
    return dx * dx + dy * dy + dz * dz;
}
float DoorSqrt(float v); // the freestanding Newton sqrt (door
                         // section; no libm in this link)
float Dist3(const Vector3& a, const Vector3& b) {
    return DoorSqrt(Dist3Sq(a, b.x, b.y, b.z));
}

struct SheriffStation {
    // Config (from the OAI recipe).
    const char* label;
    float trigX, trigY, trigZ;
    const char* capIpl;
    const char* formA; // primary milo name
    const char* formB; // trailing-underscore form
    const char* formC; // OAI short alias
    float intX, intY, intZ;
    // Runtime.
    int32_t stage; // 0 idle, 1 opening, 2 open, 3 incomplete (60 s)
    int32_t formsTried; // bitmask: 1 = A, 2 = B, 4 = C
    int32_t activeForm; // 0 none, 1 = A, 2 = B, 3 = C
    int32_t nextFormAt;
    int32_t deadline;
    bool interiorSeen;
    bool interiorDone;
    int32_t interiorHow; // 0 pending, 1 sequence applied, 2 already open,
                         // 3 skipped (native unavailable)
    int32_t skippedCalls;
};
SheriffStation g_sandy = {
    "Sandy Shores Sheriff", 1856.0f, 3684.0f, 35.0f, "sheriff_cap",
    "lr_cs4_10_interior_v_sheriff_milo",
    "lr_cs4_10_interior_v_sheriff_milo_", "v_sheriff",
    1853.0f, 3688.0f, 35.0f,
    0, 0, 0, 0, 0, false, false, 0, 0,
};
SheriffStation g_paleto = {
    "Paleto Bay Sheriff", -445.0f, 6017.0f, 32.0f, "cs1_16_sheriff_cap",
    "hei_cs1_16_interior_v_sheriff2_milo",
    "hei_cs1_16_interior_v_sheriff2_milo_", "v_sheriff2",
    -447.0f, 6013.5f, 32.3f,
    0, 0, 0, 0, 0, false, false, 0, 0,
};

void SheriffTick(SheriffStation& s, const Vector3& pos, int32_t now) {
    if (s.stage == 2 || s.stage == 3) return;
    if (s.stage == 0) {
        if (Dist3Sq(pos, s.trigX, s.trigY, s.trigZ) >
            kStationTrigger * kStationTrigger)
            return;
        // Trigger: drop the cap and request the primary name. (The
        // office doors are DoorLock's job, not this section's.)
        if (g_stNatives.removeIpl) STREAMING::REMOVE_IPL(s.capIpl);
        else ++s.skippedCalls;
        if (g_stNatives.requestIpl) {
            STREAMING::REQUEST_IPL(s.formA);
            s.formsTried |= 1;
        } else ++s.skippedCalls;
        s.stage = 1;
        s.nextFormAt = now + 5000;
        s.deadline = now + 60000;
        g_stationLogDirty = true;
        return;
    }
    // Stage 1: opening. Which name form did the streamer accept?
    if (s.activeForm == 0 && g_stNatives.isIplActive) {
        if ((s.formsTried & 1) && STREAMING::IS_IPL_ACTIVE(s.formA))
            s.activeForm = 1;
        else if ((s.formsTried & 2) && STREAMING::IS_IPL_ACTIVE(s.formB))
            s.activeForm = 2;
        else if ((s.formsTried & 4) && STREAMING::IS_IPL_ACTIVE(s.formC))
            s.activeForm = 3;
        if (s.activeForm != 0) g_stationLogDirty = true;
    }
    // Fallback chain: ~5 s per form while nothing has activated and
    // the interior has not shown up under an earlier form.
    if (s.activeForm == 0 && !s.interiorSeen && now >= s.nextFormAt) {
        if (!(s.formsTried & 2) && g_stNatives.requestIpl) {
            STREAMING::REQUEST_IPL(s.formB);
            s.formsTried |= 2;
            s.nextFormAt = now + 5000;
            g_stationLogDirty = true;
        } else if (!(s.formsTried & 4) && g_stNatives.requestIpl) {
            STREAMING::REQUEST_IPL(s.formC);
            s.formsTried |= 4;
            s.nextFormAt = now + 5000;
            g_stationLogDirty = true;
        }
    }
    // Interior handling, mirroring OAI: once the instance is valid at
    // the office coords, pin + activate + un-disable + un-cap (only
    // the steps the instance's state calls for).
    if (!s.interiorDone) {
        if (!g_stNatives.getInterior || !g_stNatives.isValidInterior) {
            s.interiorHow = 3;
            s.interiorDone = true;
            ++s.skippedCalls;
            g_stationLogDirty = true;
        } else {
            const auto interior = INTERIORS::GET_INTERIOR_AT_COORDS(
                MakeVec(s.intX, s.intY, s.intZ));
            if (INTERIORS::IS_VALID_INTERIOR(interior)) {
                s.interiorSeen = true;
                const bool dis =
                    g_stNatives.isDisabled &&
                    INTERIORS::IS_INTERIOR_DISABLED(interior);
                const bool cap =
                    g_stNatives.isCapped &&
                    INTERIORS::IS_INTERIOR_CAPPED(interior);
                if (dis || cap) {
                    if (g_stNatives.pinInterior)
                        INTERIORS::PIN_INTERIOR_IN_MEMORY(interior);
                    else ++s.skippedCalls;
                    if (g_stNatives.setInteriorActive)
                        STREAMING::SET_INTERIOR_ACTIVE(interior, true);
                    else ++s.skippedCalls;
                    if (dis) {
                        if (g_stNatives.disableInterior)
                            INTERIORS::DISABLE_INTERIOR(interior, false);
                        else ++s.skippedCalls;
                    }
                    if (cap) {
                        if (g_stNatives.capInterior)
                            INTERIORS::CAP_INTERIOR(interior, false);
                        else ++s.skippedCalls;
                    }
                    s.interiorHow = 1;
                } else if (s.activeForm != 0 ||
                           !g_stNatives.isIplActive ||
                           s.formsTried == 7) {
                    // Already open. The requested form's activation is
                    // the normal evidence; when IS_IPL_ACTIVE is
                    // unavailable, or every form was tried without the
                    // active check ever firing, a valid open interior
                    // at the office coords is the only evidence there
                    // is — the instance cannot exist there without
                    // its IPL streamed in.
                    s.interiorHow = 2;
                }
                if (dis || cap || s.interiorHow == 2) {
                    s.interiorDone = true;
                    g_stationLogDirty = true;
                }
            }
        }
    }
    // Completion: the interior sequence ran (or the requested form is
    // active with the interior open).
    if (s.interiorDone &&
        (s.activeForm != 0 || s.interiorHow == 1 || s.interiorHow == 2 ||
         s.interiorHow == 3)) {
        s.stage = 2;
        g_stationLogDirty = true;
    } else if (now >= s.deadline) {
        s.stage = 3; // logged as incomplete; nothing is unloaded
        g_stationLogDirty = true;
    }
}

// MRPD lobby doors (OAI_PoliceStationRooms): two unstreamed doors
// unlocked by model + coords. The native records the lock state for
// doors of the type near the position, so it is applied on entering
// the trigger radius and re-applied every second while the player
// stays in range, exactly as OAI re-runs its proc in range.
// DoorLock sole authority (his standing policy; AUDIT-G F-G3): a
// door DoorLock has claimed (a record in its session table, keyed
// by model + coords rounded to 0.1 — DoorLockClaimed, defined in
// the DoorLock section that owns the table) is NOT written here at
// all: DoorLock's own enforcement owns its recorded state from
// then on, locked or unlocked, so a player's DoorLock lock at
// MRPD is never fought by this section's unlock. Only doors
// DoorLock has never claimed keep the unlock assertion below, so
// an untouched lobby door stays unlocked, as before.
bool DoorLockClaimed(uint32_t model, float x, float y, float z);
constexpr uint32_t kMrpdDoorModelA =
    uint32_t(-1320876379); // at (446.5728, -980.0104, 30.8393)
constexpr uint32_t kMrpdDoorModelB =
    uint32_t(749848321); // at (453.0793, -983.1894, 30.83926)
struct MrpdDoorState {
    int32_t stage = 0; // 0 waiting, 1 unlocked (re-applying in range),
                       // 2 settled (left range) or skipped
    int32_t nextApplyAt = 0;
    bool skipped = false;
};
MrpdDoorState g_mrpdDoors;

void ApplyMrpdDoors() {
    if (!DoorLockClaimed(kMrpdDoorModelA, 446.5728f, -980.0104f,
                         30.8393f))
        OBJECT::SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(
            kMrpdDoorModelA, MakeVec(446.5728f, -980.0104f, 30.8393f),
            false, 0.0f, 0.0f, 0.0f);
    if (!DoorLockClaimed(kMrpdDoorModelB, 453.0793f, -983.1894f,
                         30.83926f))
        OBJECT::SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(
            kMrpdDoorModelB, MakeVec(453.0793f, -983.1894f, 30.83926f),
            false, 0.0f, 0.0f, 0.0f);
}

void MrpdDoorsTick(const Vector3& pos, int32_t now) {
    if (g_mrpdDoors.stage == 2) return;
    const bool inRange =
        Dist3Sq(pos, 447.0f, -980.0f, 31.0f) <=
        kStationTrigger * kStationTrigger;
    if (g_mrpdDoors.stage == 0) {
        if (!inRange) return;
        if (!g_stNatives.unstreamedDoor) {
            g_mrpdDoors.skipped = true;
            g_mrpdDoors.stage = 2;
            g_stationLogDirty = true;
            return;
        }
        ApplyMrpdDoors();
        g_mrpdDoors.stage = 1;
        g_mrpdDoors.nextApplyAt = now + 1000;
        g_stationLogDirty = true;
        return;
    }
    // Stage 1: keep the unlock asserted while in range; settle once
    // the player leaves (the recorded state persists).
    if (!inRange) {
        g_mrpdDoors.stage = 2;
        g_stationLogDirty = true;
    } else if (now >= g_mrpdDoors.nextApplyAt) {
        ApplyMrpdDoors();
        g_mrpdDoors.nextApplyAt = now + 1000;
    }
}

void StationAccessTick() {
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    ProbeStationNatives();
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
    const int32_t now = MISC::GET_GAME_TIMER();
    SheriffTick(g_sandy, pos, now);
    SheriffTick(g_paleto, pos, now);
    MrpdDoorsTick(pos, now);
}

// ---------- station log (stations.txt) ---------------------------------------

void LogCat(char* buf, int& len, int cap, const char* s) {
    while (*s && len < cap - 1) buf[len++] = *s++;
    buf[len] = '\0';
}
void LogNum(char* buf, int& len, int cap, int32_t v) {
    StrBuf tmp;
    tmp.Num(v);
    LogCat(buf, len, cap, tmp.buf);
}
void LogHex32(char* buf, int& len, int cap, uint32_t v) {
    LogCat(buf, len, cap, "0x");
    for (int32_t shift = 28; shift >= 0; shift -= 4) {
        const uint32_t nib = (v >> shift) & 0xFu;
        const char c = char(nib < 10 ? '0' + nib : 'a' + (nib - 10));
        if (len < cap - 1) { buf[len++] = c; buf[len] = '\0'; }
    }
}
const char* SheriffStageName(int32_t stage) {
    switch (stage) {
        case 1: return "opening";
        case 2: return "open";
        case 3: return "incomplete";
        default: return "idle";
    }
}
const char* SheriffFormName(const SheriffStation& s) {
    switch (s.activeForm) {
        case 1: return s.formA;
        case 2: return s.formB;
        case 3: return s.formC;
        default: return "none";
    }
}
void LogSheriff(char* buf, int& len, int cap, const SheriffStation& s) {
    LogCat(buf, len, cap, s.label);
    LogCat(buf, len, cap, ": stage=");
    LogCat(buf, len, cap, SheriffStageName(s.stage));
    LogCat(buf, len, cap, " form=");
    LogCat(buf, len, cap, SheriffFormName(s));
    LogCat(buf, len, cap, " interior=");
    LogCat(buf, len, cap,
           s.interiorHow == 1 ? "opened"
           : s.interiorHow == 2 ? "already open"
           : s.interiorHow == 3 ? "skipped"
                                : "pending");
    if (s.skippedCalls > 0) {
        LogCat(buf, len, cap, " skippedCalls=");
        LogNum(buf, len, cap, s.skippedCalls);
    }
    LogCat(buf, len, cap, "\n");
}

// Station blip state lives here, above SaveStationLog, so the log
// can report it; the keeper that maintains it is in the station
// blips section further down. The diag fields exist because of the
// LSIA evidence (2026-10-17): a pause-map screenshot showed one of
// our blips rendered as the default "Point Of Interest" pin and no
// "Police Station" legend entry at all — the blips ARE created, but
// SET_BLIP_SPRITE(60) does not stick. spriteStatus records the
// NativeCallStatus of the most recent SET_BLIP_SPRITE invoke
// (0 = NativeCall_Ok) and spriteRead the most recent GET_BLIP_SPRITE
// readback, so one hardware run separates "the call failed" from
// "the call succeeded but the game kept sprite 1".
constexpr int32_t kStationCount =
    int32_t(sizeof(kStations) / sizeof(kStations[0]));
Blip g_stationBlips[kStationCount] = {}; // per-station handle, 0 = none
struct StationBlipDiag {
    int32_t spriteStatus = -1; // last SET_BLIP_SPRITE status, -1 = never
    int32_t spriteRead = -1;   // last GET_BLIP_SPRITE value, -1 = never
};
StationBlipDiag g_stationBlipDiag[kStationCount];

// DoorLock toggle log: the DoorLock section (further down) formats
// one line per toggle into this ring — primary model + coords, the
// new state, and the pairing outcome (partner model/coords/heading
// diff, or the nearest other catalog door the pair scan saw, or
// that the scan had not completed) — and SaveStationLog prints it
// as stations.txt's DoorLock section. One hardware run must show
// whether pairing v2 engages and, when it does not, why not.
char g_doorLog[kDoorLogEntries][kDoorLogLineCap] = {};
int32_t g_doorLogHead = 0;  // next write slot
int32_t g_doorLogCount = 0; // lines written, capped at kDoorLogEntries

void LogDoors(char* buf, int& len, int cap) {
    LogCat(buf, len, cap, "DoorLock toggles (coords x10):\n");
    if (g_doorLogCount == 0) {
        LogCat(buf, len, cap, "  (none yet)\n");
        return;
    }
    const int32_t start =
        (g_doorLogHead + kDoorLogEntries - g_doorLogCount) %
        kDoorLogEntries;
    for (int32_t i = 0; i < g_doorLogCount; ++i) {
        LogCat(buf, len, cap, "  ");
        LogCat(buf, len, cap, g_doorLog[(start + i) % kDoorLogEntries]);
        LogCat(buf, len, cap, "\n");
    }
}

// Pullover event log: the Pullover section (further down) pushes
// one line per target acquired / lost (the sticky targeting), one
// per stop start (target model + how it latched) and one per stop
// end (with the end reason) into this ring — the DoorLock ring's
// pattern — and SaveStationLog prints it as stations.txt's
// Pullover section. One hardware run then proves which path ends
// stops and whether acquisition held its car (the first build's
// instant self-cancel, 2026-10-18, left no trace anywhere; that
// is what this ring exists to prevent).
constexpr int32_t kStopLogEntries = 32; // was 8: the section
// 9 acquire/lost churn (two lines per passing car while
// cruising at stage 3) evicted a whole session's start/end
// lines within one drive — the 2026-10-18 evening file
// showed four target pairs and no starts at all, which
// reads as a latch failure until the ring is accounted
// for. 32 lines keeps a session's stops on the record
// alongside the churn (section 23).
char g_stopLog[kStopLogEntries][kStopLogLineCap] = {};
int32_t g_stopLogHead = 0;  // next write slot
int32_t g_stopLogCount = 0; // lines written, capped at kStopLogEntries

void StopLogTarget(char* line, int& len, int cap, const char* name,
                   uint32_t model) {
    if (name) {
        LogCat(line, len, cap, name);
    } else {
        LogCat(line, len, cap, "unlisted ");
        LogHex32(line, len, cap, model);
    }
}
void StopLogStart(const char* name, uint32_t model, const char* via) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "start target=");
    StopLogTarget(line, len, cap, name, model);
    LogCat(line, len, cap, " via=");
    LogCat(line, len, cap, via);
    g_stationLogDirty = true;
}
void StopLogAcquire(const char* name, uint32_t model) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "target=");
    StopLogTarget(line, len, cap, name, model);
    g_stationLogDirty = true;
}
void StopLogLost(const char* name, uint32_t model) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "lost target=");
    StopLogTarget(line, len, cap, name, model);
    g_stationLogDirty = true;
}
void StopLogEnd(const char* why, const char* name, uint32_t model) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "end why=");
    LogCat(line, len, cap, why);
    LogCat(line, len, cap, " target=");
    StopLogTarget(line, len, cap, name, model);
    g_stationLogDirty = true;
}
void StopLogCp(const char* line) {
    char* out = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    out[0] = '\0';
    LogCat(out, len, cap, line);
    g_stationLogDirty = true;
}
// Callout event log: the callout lines' own ring, the
// StopLog pattern above on a separate array. The shared
// 32-line Pullover ring evicted a whole scene's
// accept/build/arrive lines under one chase's
// pursuit/backup chatter (stations_14_ttws.txt, 2026-11-15:
// the Aggressive Driver scene's start lines were gone by
// the time its code4 line printed), so a manager session's
// per-start lines were unreadable by the end. Every callout
// line — CalloutLog, built, arrive, spot, blip, choreo,
// plus the manager refusal / spot-fail lines — writes here
// instead, and SaveStationLog prints it as its own
// "Callout events" section right after the Pullover
// section, ahead of the DLS runtime flood. 24 lines holds
// about four full callout lifecycles (start, accepted,
// spot, built, arrive, end); the 4096-byte composition
// buffer caps the section's printed size, so a larger ring
// would only truncate its own newest lines.
constexpr int32_t kCalloutLogEntries = 24;
char g_calloutLogRing[kCalloutLogEntries][kStopLogLineCap] = {};
int32_t g_calloutLogHead = 0;  // next write slot
int32_t g_calloutLogCount = 0; // lines written, capped at kCalloutLogEntries
void CalloutLogCp(const char* line) {
    char* out = g_calloutLogRing[g_calloutLogHead];
    g_calloutLogHead = (g_calloutLogHead + 1) % kCalloutLogEntries;
    if (g_calloutLogCount < kCalloutLogEntries) ++g_calloutLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    out[0] = '\0';
    LogCat(out, len, cap, line);
    g_stationLogDirty = true;
}
// The citation, in the stop-log family style: target, the
// driver's citation count after it, and — with section 19's
// offence citation — the offence count, the fine total and the
// offences' compact log names (';'-joined, composed by the
// issuer). The 128-char line clips a very long name list
// gracefully (LogCat is cap-bounded); the journal carries every
// offence exactly, one EV_OFFENCE each.
void StopLogTicket(const char* name, uint32_t model, int32_t citations,
                   int32_t offCount, int32_t total, const char* names) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "ticket target=");
    StopLogTarget(line, len, cap, name, model);
    LogCat(line, len, cap, " citations=");
    LogNum(line, len, cap, citations);
    LogCat(line, len, cap, " offences=");
    LogNum(line, len, cap, offCount);
    LogCat(line, len, cap, " total=$");
    LogNum(line, len, cap, total);
    LogCat(line, len, cap, " names=");
    LogCat(line, len, cap, names);
    g_stationLogDirty = true;
}
// The Stop The Ped outcomes (section 18), same family style: one
// line per executed test/search, target plus the result Records
// will also find in the journal (EV_BREATHALYZER and friends).
void StopLogBac(char* line, int& len, int cap, int32_t bac) {
    LogCat(line, len, cap, " bac=0.");
    if (bac < 10) LogCat(line, len, cap, "0");
    LogNum(line, len, cap, bac);
}
void StopLogBreathalyzer(const char* name, uint32_t model, int32_t bac,
                         int32_t code) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "breathalyzer target=");
    StopLogTarget(line, len, cap, name, model);
    if (code == 3) {
        // Fail-to-provide: no reading exists, so no bac
        // segment — the refusal IS the result.
        LogCat(line, len, cap, " result=refused");
        g_stationLogDirty = true;
        return;
    }
    StopLogBac(line, len, cap, bac);
    LogCat(line, len, cap, " result=");
    LogCat(line, len, cap,
           code == 2 ? "over" : code == 1 ? "under" : "sober");
    g_stationLogDirty = true;
}
void StopLogDrugSwab(const char* name, uint32_t model, bool positive) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "drugswab target=");
    StopLogTarget(line, len, cap, name, model);
    LogCat(line, len, cap, " result=");
    LogCat(line, len, cap, positive ? "positive" : "negative");
    g_stationLogDirty = true;
}
void StopLogFrisk(const char* name, uint32_t model, bool found,
                  const char* item, bool firearmUnlicensed) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "frisk target=");
    StopLogTarget(line, len, cap, name, model);
    LogCat(line, len, cap, " result=");
    if (found) {
        LogCat(line, len, cap, "found item=");
        LogCat(line, len, cap, item);
        // The illegal-carry discovery marker (2026-10-30):
        // the caller sets it ONLY on the truth-driven find
        // (StopFrisk's FriskFirearmFind branch) — a random
        // draw of the same item never carries it.
        if (firearmUnlicensed)
            LogCat(line, len, cap, " firearm=unlicensed");
    } else {
        LogCat(line, len, cap, "clean");
    }
    g_stationLogDirty = true;
}
// One line per EXECUTED area search (section 20): the area is
// part of the result now — section 18's whole-car line and its
// spot wording are superseded with the search menu.
void StopLogVehSearch(const char* name, uint32_t model, const char* area,
                      bool found, const char* item) {
    char* line = g_stopLog[g_stopLogHead];
    g_stopLogHead = (g_stopLogHead + 1) % kStopLogEntries;
    if (g_stopLogCount < kStopLogEntries) ++g_stopLogCount;
    int len = 0;
    const int cap = kStopLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "vehsearch target=");
    StopLogTarget(line, len, cap, name, model);
    LogCat(line, len, cap, " area=");
    LogCat(line, len, cap, area);
    LogCat(line, len, cap, " result=");
    if (found) {
        LogCat(line, len, cap, "found item=");
        LogCat(line, len, cap, item);
    } else {
        LogCat(line, len, cap, "clean");
    }
    g_stationLogDirty = true;
}
void LogStops(char* buf, int& len, int cap) {
    LogCat(buf, len, cap, "Pullover events:\n");
    if (g_stopLogCount == 0) {
        LogCat(buf, len, cap, "  (none yet)\n");
        return;
    }
    const int32_t start =
        (g_stopLogHead + kStopLogEntries - g_stopLogCount) %
        kStopLogEntries;
    for (int32_t i = 0; i < g_stopLogCount; ++i) {
        LogCat(buf, len, cap, "  ");
        LogCat(buf, len, cap, g_stopLog[(start + i) % kStopLogEntries]);
        LogCat(buf, len, cap, "\n");
    }
}

void LogCalloutEvents(char* buf, int& len, int cap) {
    LogCat(buf, len, cap, "Callout events:\n");
    if (g_calloutLogCount == 0) {
        LogCat(buf, len, cap, "  (none yet)\n");
        return;
    }
    const int32_t start =
        (g_calloutLogHead + kCalloutLogEntries - g_calloutLogCount) %
        kCalloutLogEntries;
    for (int32_t i = 0; i < g_calloutLogCount; ++i) {
        LogCat(buf, len, cap, "  ");
        LogCat(buf, len, cap,
               g_calloutLogRing[(start + i) % kCalloutLogEntries]);
        LogCat(buf, len, cap, "\n");
    }
}

void LogDlsScan(char* buf, int& len, int cap) {
    const DlsScanLog& L = g_dlsScanLog;
    LogCat(buf, len, cap, "DLS table: scan=");
    if (L.state == 1) {
        LogCat(buf, len, cap, "found ms=");
        LogNum(buf, len, cap, L.ms);
        LogCat(buf, len, cap, " early=");
        LogNum(buf, len, cap, L.early);
        LogCat(buf, len, cap, " blocks=");
        LogNum(buf, len, cap, L.blocks);
        LogCat(buf, len, cap, " tbl=");
        LogNum(buf, len, cap, L.anchorId);
    } else if (L.state == 2) {
        LogCat(buf, len, cap, "notfound");
    } else {
        LogCat(buf, len, cap, "running");
    }
    LogCat(buf, len, cap, " rej=");
    LogNum(buf, len, cap, L.rejects);
    LogCat(buf, len, cap, "\n");
    // Bind rows (the render-binding fix's receipt): persistent
    // per-id rows, reprinted on every stations write once
    // recorded.
    if (DlsBindLogCount() > 0) {
        LogCat(buf, len, cap, "DLS bind:\n");
        for (int32_t i = 0; i < DlsBindLogCount(); ++i) {
            LogCat(buf, len, cap, "  ");
            LogCat(buf, len, cap, DlsBindLogLine(i));
            LogCat(buf, len, cap, "\n");
        }
    }
    const DlsStageLog& S = g_dlsStageLog;
    LogCat(buf, len, cap, "DLS stage: ");
    if (!S.valid) {
        LogCat(buf, len, cap, "none written\n");
        return;
    }
    LogCat(buf, len, cap, "n=");
    LogNum(buf, len, cap, S.stage);
    LogCat(buf, len, cap, " items=");
    LogNum(buf, len, cap, S.items);
    LogCat(buf, len, cap, " phases=");
    LogNum(buf, len, cap, S.phases);
    LogCat(buf, len, cap, " steady=");
    LogNum(buf, len, cap, S.steady);
    LogCat(buf, len, cap, " steadyon=");
    LogNum(buf, len, cap, S.steadyOn);
    LogCat(buf, len, cap, " bright=");
    LogNum(buf, len, cap, S.bright);
    LogCat(buf, len, cap, " boost=");
    LogNum(buf, len, cap, S.boost);
    LogCat(buf, len, cap, " bpm=");
    LogNum(buf, len, cap, S.bpm);
    LogCat(buf, len, cap, " siren=");
    LogNum(buf, len, cap, S.siren);
    LogCat(buf, len, cap, " pin=");
    LogNum(buf, len, cap, S.pin);
    LogCat(buf, len, cap, "\n");
}

// DLS runtime events for stations.txt (published by the
// DLS pin driver + the siren runtime in the DLS engine
// section): engagements, releases, diagnoses and the
// siren state lines — the hardware evidence for the v23
// pin and the siren="off" runtime. The station-log rings'
// pattern; SaveStationLog prints it under the DLS lines.
constexpr int32_t kDlsRtLogEntries = 24;
constexpr int32_t kDlsRtLogLineCap = 160;
char g_dlsRtLog[kDlsRtLogEntries][kDlsRtLogLineCap] = {};
int32_t g_dlsRtLogHead = 0;
int32_t g_dlsRtLogCount = 0;

void DlsRtLogPush(const char* text) {
    char* line = g_dlsRtLog[g_dlsRtLogHead];
    g_dlsRtLogHead = (g_dlsRtLogHead + 1) % kDlsRtLogEntries;
    if (g_dlsRtLogCount < kDlsRtLogEntries) ++g_dlsRtLogCount;
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, kDlsRtLogLineCap, text);
    g_stationLogDirty = true;
}

void LogDlsRt(char* buf, int& len, int cap) {
    LogCat(buf, len, cap, "DLS runtime:\n");
    if (g_dlsRtLogCount == 0) {
        LogCat(buf, len, cap, "  (none yet)\n");
        return;
    }
    const int32_t start =
        (g_dlsRtLogHead + kDlsRtLogEntries - g_dlsRtLogCount) %
        kDlsRtLogEntries;
    for (int32_t i = 0; i < g_dlsRtLogCount; ++i) {
        LogCat(buf, len, cap, "  ");
        LogCat(buf, len, cap,
               g_dlsRtLog[(start + i) % kDlsRtLogEntries]);
        LogCat(buf, len, cap, "\n");
    }
}

void LogBlips(char* buf, int& len, int cap) {
    LogCat(buf, len, cap, "Station blips:\n");
    for (int32_t i = 0; i < kStationCount; ++i) {
        LogCat(buf, len, cap, "  ");
        LogCat(buf, len, cap, kStations[i].name);
        LogCat(buf, len, cap, ": handle=");
        LogNum(buf, len, cap, int32_t(g_stationBlips[i]));
        LogCat(buf, len, cap, " spriteSet=");
        if (g_stationBlipDiag[i].spriteStatus < 0)
            LogCat(buf, len, cap, "-");
        else
            LogNum(buf, len, cap, g_stationBlipDiag[i].spriteStatus);
        LogCat(buf, len, cap, " spriteNow=");
        if (g_stationBlipDiag[i].spriteRead < 0)
            LogCat(buf, len, cap, "-");
        else
            LogNum(buf, len, cap, g_stationBlipDiag[i].spriteRead);
        LogCat(buf, len, cap, "\n");
    }
}

// CompuTeLink MG-menu gate events for stations.txt (published
// by the CompuTeLink section): one line per opener press the
// gate suppressed — the retest's proof that the gate, not a
// dead opener, kept the shell closed while the MG menu owned
// the pad (COMPULITE.md: the mgprobe verdict, 2026-10-19).
// The DoorLock ring's pattern; SaveStationLog prints it.
constexpr int32_t kCompGateLogEntries = 16;
constexpr int32_t kCompGateLogLineCap = 48;
char g_compGateLog[kCompGateLogEntries][kCompGateLogLineCap] = {};
int32_t g_compGateLogHead = 0;  // next write slot
int32_t g_compGateLogCount = 0; // lines written, capped at
                                // kCompGateLogEntries

void CompGateLogPush(int32_t now) {
    char* line = g_compGateLog[g_compGateLogHead];
    g_compGateLogHead =
        (g_compGateLogHead + 1) % kCompGateLogEntries;
    if (g_compGateLogCount < kCompGateLogEntries)
        ++g_compGateLogCount;
    int len = 0;
    const int cap = kCompGateLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "computelink gate blocked mg-open t=");
    LogNum(line, len, cap, now);
    g_stationLogDirty = true;
}


// Headlight fire events for stations.txt (published by the
// headlight section): one line per tap/hold fire — the raw
// state outs read before the write, whether that read was
// sentinel-valid (ok=), which state the branch ran on
// (src=read / tracked / none), the write issued, and the raw
// outs read after. This is the conviction instrument for the
// headlight latch (docs/HEADLIGHT-STANIER-INVESTIGATION.md
// §5): src=read lines with post= agreeing with his eyes close
// the case on the press sample alone; src=tracked lines prove
// the port never writes the GET_VEHICLE_LIGHTS_STATE outs.
// The CompGate ring's pattern; SaveStationLog prints it.
constexpr int32_t kHlLogEntries = 16;
char g_hlLog[kHlLogEntries][kHlLogLineCap] = {};
int32_t g_hlLogHead = 0;  // next write slot
int32_t g_hlLogCount = 0; // lines written, capped at
                          // kHlLogEntries

void HlLogPush(const char* text) {
    char* line = g_hlLog[g_hlLogHead];
    g_hlLogHead = (g_hlLogHead + 1) % kHlLogEntries;
    if (g_hlLogCount < kHlLogEntries) ++g_hlLogCount;
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, kHlLogLineCap, text);
    g_stationLogDirty = true;
}

// Civilian face events for stations.txt (published by the
// face capture/restore helpers in the duty section, EUP
// Stage 2): one line per face restore, per skip and per
// log-only save failure — the station-log rings' pattern;
// SaveStationLog prints it.
constexpr int32_t kFaceLogEntries = 16;
constexpr int32_t kFaceLogLineCap = 96;
char g_faceLog[kFaceLogEntries][kFaceLogLineCap] = {};
int32_t g_faceLogHead = 0;  // next write slot
int32_t g_faceLogCount = 0; // lines written, capped at
                            // kFaceLogEntries

void FaceLogRestored(uint32_t token, int32_t overlays) {
    char* line = g_faceLog[g_faceLogHead];
    g_faceLogHead = (g_faceLogHead + 1) % kFaceLogEntries;
    if (g_faceLogCount < kFaceLogEntries) ++g_faceLogCount;
    int len = 0;
    const int cap = kFaceLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "civ face restored token=");
    LogHex32(line, len, cap, token);
    LogCat(line, len, cap, " overlays=");
    LogNum(line, len, cap, overlays);
    g_stationLogDirty = true;
}
void FaceLogSkipped(const char* reason) {
    char* line = g_faceLog[g_faceLogHead];
    g_faceLogHead = (g_faceLogHead + 1) % kFaceLogEntries;
    if (g_faceLogCount < kFaceLogEntries) ++g_faceLogCount;
    int len = 0;
    const int cap = kFaceLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "civ face skipped reason=");
    LogCat(line, len, cap, reason);
    g_stationLogDirty = true;
}
void FaceLogSaveFailed(uint32_t token) {
    char* line = g_faceLog[g_faceLogHead];
    g_faceLogHead = (g_faceLogHead + 1) % kFaceLogEntries;
    if (g_faceLogCount < kFaceLogEntries) ++g_faceLogCount;
    int len = 0;
    const int cap = kFaceLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "civ face save failed token=");
    LogHex32(line, len, cap, token);
    g_stationLogDirty = true;
}

void SaveStationLog() {
    char buf[4096]{};
    int len = 0;
    const int cap = int(sizeof(buf));
    LogCat(buf, len, cap, "LSPDNX station access (phase 1)\nMRPD ipl: ");
    LogCat(buf, len, cap,
           g_mrpdIplForm == 1 ? "primary active"
           : g_mrpdIplForm == 2 ? "underscore active"
           : g_mrpdIplAltRequested ? "requested (both forms)"
           : g_mrpdIplRequested ? "requested (primary)"
                                : "not requested");
    LogCat(buf, len, cap, "\n");
    LogSheriff(buf, len, cap, g_sandy);
    LogSheriff(buf, len, cap, g_paleto);
    LogCat(buf, len, cap, "MRPD lobby doors: ");
    LogCat(buf, len, cap,
           g_mrpdDoors.skipped ? "skipped (native unavailable)"
           : g_mrpdDoors.stage == 0 ? "pending"
                                    : "unlocked");
    LogCat(buf, len, cap, "\n");
    // Crash bisect probe, text-only stage (fourth
    // render-thread crash, 2026-11-15): one-time build
    // marker — the live dispatch box AND the pursuit panel
    // draw TEXT ONLY in this build (no background rect),
    // and since the merged display (2026-11-15, his order)
    // the two draw as ONE merged block when both are live,
    // so a crash/no-crash session is unambiguously
    // attributable to THIS build, not to 7ee9e86e (the two
    // panels text-only but still stacked as two blocks).
    LogCat(buf, len, cap,
           "live box + pursuit merged text-only (bisect probe)\n");
    if (g_stNatives.probed) {
        const StationNatives& n = g_stNatives;
        if (!n.requestIpl || !n.removeIpl || !n.isIplActive ||
            !n.getInterior || !n.isValidInterior || !n.isDisabled ||
            !n.isCapped || !n.pinInterior || !n.setInteriorActive ||
            !n.disableInterior || !n.capInterior ||
            !n.unstreamedDoor) {
            LogCat(buf, len, cap, "natives unavailable:");
            if (!n.requestIpl) LogCat(buf, len, cap, " REQUEST_IPL");
            if (!n.removeIpl) LogCat(buf, len, cap, " REMOVE_IPL");
            if (!n.isIplActive) LogCat(buf, len, cap, " IS_IPL_ACTIVE");
            if (!n.getInterior)
                LogCat(buf, len, cap, " GET_INTERIOR_AT_COORDS");
            if (!n.isValidInterior)
                LogCat(buf, len, cap, " IS_VALID_INTERIOR");
            if (!n.isDisabled) LogCat(buf, len, cap, " IS_INTERIOR_DISABLED");
            if (!n.isCapped) LogCat(buf, len, cap, " IS_INTERIOR_CAPPED");
            if (!n.pinInterior)
                LogCat(buf, len, cap, " PIN_INTERIOR_IN_MEMORY");
            if (!n.setInteriorActive)
                LogCat(buf, len, cap, " SET_INTERIOR_ACTIVE");
            if (!n.disableInterior) LogCat(buf, len, cap, " DISABLE_INTERIOR");
            if (!n.capInterior) LogCat(buf, len, cap, " CAP_INTERIOR");
            if (!n.unstreamedDoor)
                LogCat(buf, len, cap,
                       " SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE");
            LogCat(buf, len, cap, "\n");
        }
    }
    LogBlips(buf, len, cap);
    LogDoors(buf, len, cap);
    LogStops(buf, len, cap);
    LogCalloutEvents(buf, len, cap);
    LogDlsScan(buf, len, cap);
    LogDlsRt(buf, len, cap);
    // Traffic Manager (state published into g_tmLog by the TM
    // section): the catalog validation outcome is the hardware
    // census for which of the shipped props stream on this
    // port, so it belongs in the log he already sends.
    LogCat(buf, len, cap, "Traffic Manager:\n  catalog: ");
    if (!g_tmLog.validated) {
        LogCat(buf, len, cap, "not validated yet");
    } else if (!g_tmLog.valNative) {
        LogCat(buf, len, cap, "validation natives unavailable");
    } else {
        LogCat(buf, len, cap, "valid ");
        LogNum(buf, len, cap, g_tmLog.valid);
        LogCat(buf, len, cap, "/");
        LogNum(buf, len, cap, kTmCatalogCount);
        if (g_tmLog.dropped[0]) {
            LogCat(buf, len, cap, " dropped: ");
            LogCat(buf, len, cap, g_tmLog.dropped);
        }
    }
    LogCat(buf, len, cap, "\n  placed ");
    LogNum(buf, len, cap, g_tmLog.placed);
    LogCat(buf, len, cap, " zones ");
    LogNum(buf, len, cap, g_tmLog.zones);
    LogCat(buf, len, cap, g_tmLog.zonesOn ? " (on)" : " (off)");
    LogCat(buf, len, cap, " braking ");
    LogCat(buf, len, cap, g_tmLog.brakingOn ? "on" : "off");
    LogCat(buf, len, cap, "\n  scenes:");
    for (int32_t i = 0; i < 4; ++i) {
        LogCat(buf, len, cap, " ");
        LogNum(buf, len, cap, i + 1);
        LogCat(buf, len, cap, "=");
        if (g_tmLog.slots[i] < 0) LogCat(buf, len, cap, "empty");
        else LogNum(buf, len, cap, g_tmLog.slots[i]);
    }
    LogCat(buf, len, cap, "\n  checkpoint: ");
    if (g_tmLog.chkState == 0) {
        LogCat(buf, len, cap, "closed");
    } else {
        LogCat(buf, len, cap,
               g_tmLog.chkState == 1 ? "setting up" : "open");
        LogCat(buf, len, cap, " layout=");
        LogCat(buf, len, cap,
               kDuiTemplates[g_tmLog.chkLayout].name);
        LogCat(buf, len, cap, " detained ");
        LogNum(buf, len, cap, g_tmLog.chkDetained);
        LogCat(buf, len, cap, " released ");
        LogNum(buf, len, cap, g_tmLog.chkReleased);
        LogCat(buf, len, cap, " dui ");
        LogNum(buf, len, cap, g_tmLog.chkDui);
        LogCat(buf, len, cap, " fled ");
        LogNum(buf, len, cap, g_tmLog.chkFled);
    }
    LogCat(buf, len, cap, "\n");
    // Records & Court summary (published by the records layer).
    LogCat(buf, len, cap, "  records: persons ");
    LogNum(buf, len, cap, g_recLog.persons);
    LogCat(buf, len, cap, " citations ");
    LogNum(buf, len, cap, g_recLog.citations);
    LogCat(buf, len, cap, " charges ");
    LogNum(buf, len, cap, g_recLog.charges);
    LogCat(buf, len, cap, " pending ");
    LogNum(buf, len, cap, g_recLog.pending);
    LogCat(buf, len, cap, " decided ");
    LogNum(buf, len, cap, g_recLog.decided);
    LogCat(buf, len, cap, "\n");
    // Radar + ALPR summary (published by the Tools tick).
    LogCat(buf, len, cap, "  tools: alpr reads ");
    LogNum(buf, len, cap, g_toolsLog.reads);
    LogCat(buf, len, cap, " hits ");
    LogNum(buf, len, cap, g_toolsLog.hits);
    LogCat(buf, len, cap, " radar overspeeds ");
    LogNum(buf, len, cap, g_toolsLog.overspeeds);
    LogCat(buf, len, cap, " sweeps ");
    LogNum(buf, len, cap, g_toolsLog.sweeps);
    LogCat(buf, len, cap, " enum calls ");
    LogNum(buf, len, cap, g_toolsLog.enumCalls);
    LogCat(buf, len, cap, " maxraw ");
    LogNum(buf, len, cap, g_toolsLog.enumMaxRaw);
    LogCat(buf, len, cap, " maxbuf0 ");
    LogNum(buf, len, cap, g_toolsLog.enumMaxBuf0);
    LogCat(buf, len, cap, " over ");
    LogNum(buf, len, cap, g_toolsLog.enumOver);
    LogCat(buf, len, cap, " canary ");
    LogNum(buf, len, cap, g_toolsLog.enumCanary);
    // CR-03 test-build stamp: proves which condition a
    // session file came from (see kToolsDrawsOffForCr03Test).
    if (kToolsDrawsOffForCr03Test)
        LogCat(buf, len, cap, " draws=OFF (CR-03 test)");
    LogCat(buf, len, cap, "\n");
    // Callouts summary (published by the Callouts section).
    LogCat(buf, len, cap, "  callouts: offered ");
    LogNum(buf, len, cap, g_calloutLog.offered);
    LogCat(buf, len, cap, " accepted ");
    LogNum(buf, len, cap, g_calloutLog.accepted);
    LogCat(buf, len, cap, " code4 ");
    LogNum(buf, len, cap, g_calloutLog.code4);
    LogCat(buf, len, cap, " arrested ");
    LogNum(buf, len, cap, g_calloutLog.arrested);
    LogCat(buf, len, cap, "\n");
    // Pursuit summary (published by the Pursuit section).
    LogCat(buf, len, cap, "  pursuit: started ");
    LogNum(buf, len, cap, g_pursuitLog.started);
    LogCat(buf, len, cap, " arrested ");
    LogNum(buf, len, cap, g_pursuitLog.arrested);
    LogCat(buf, len, cap, " lost ");
    LogNum(buf, len, cap, g_pursuitLog.lost);
    LogCat(buf, len, cap, " wrecked ");
    LogNum(buf, len, cap, g_pursuitLog.wrecked);
    LogCat(buf, len, cap, " dead ");
    LogNum(buf, len, cap, g_pursuitLog.dead);
    LogCat(buf, len, cap, " pits ");
    LogNum(buf, len, cap, g_pursuitLog.pits);
    LogCat(buf, len, cap, " pitfx ");
    LogNum(buf, len, cap, g_pursuitLog.pitFx);
    LogCat(buf, len, cap, " blocks ");
    LogNum(buf, len, cap, g_pursuitLog.blocks);
    LogCat(buf, len, cap, " denied ");
    LogNum(buf, len, cap, g_pursuitLog.denied);
    LogCat(buf, len, cap, " blockhit ");
    LogNum(buf, len, cap, g_pursuitLog.blockHit);
    LogCat(buf, len, cap, " bypass ");
    LogNum(buf, len, cap, g_pursuitLog.blockBypass);
    LogCat(buf, len, cap, " spiked ");
    LogNum(buf, len, cap, g_pursuitLog.blockSpike);
    LogCat(buf, len, cap, " officerdown ");
    LogNum(buf, len, cap, g_pursuitLog.officerDown);
    LogCat(buf, len, cap, "\n");
    // Welcome screen (published by the Welcome section): the
    // session's one show / dismiss / gate-lift trail.
    if (g_welcomeLog.shown) {
        LogCat(buf, len, cap, "  welcome show\n");
        if (g_welcomeLog.dismissed) {
            LogCat(buf, len, cap, "  welcome dismiss why=");
            if (g_welcomeLog.dismissWhy < 0)
                LogCat(buf, len, cap, "timeout");
            else
                LogNum(buf, len, cap, g_welcomeLog.dismissWhy);
            LogCat(buf, len, cap, "\n");
        }
        if (g_welcomeLog.failsafe) {
            LogCat(buf, len, cap, "  welcome gate failsafe hold=");
            LogNum(buf, len, cap, g_welcomeLog.holdId);
            LogCat(buf, len, cap, "\n");
        }
        if (g_welcomeLog.lifted) {
            LogCat(buf, len, cap, "  welcome gate lift dt=");
            LogNum(buf, len, cap, g_welcomeLog.liftMs);
            LogCat(buf, len, cap, "\n");
        }
    }
    // CompuTeLink MG-menu gate (published by the CompuTeLink
    // section): one line per suppressed opener press.
    if (g_compGateLogCount > 0) {
        const int32_t start =
            (g_compGateLogHead + kCompGateLogEntries -
             g_compGateLogCount) %
            kCompGateLogEntries;
        for (int32_t i = 0; i < g_compGateLogCount; ++i) {
            LogCat(buf, len, cap,
                   g_compGateLog[(start + i) %
                                 kCompGateLogEntries]);
            LogCat(buf, len, cap, "\n");
        }
    }
    // Civ invalidate failures (published by CivStore::Invalidate,
    // AUDIT-H H-02): the consumed-snapshot write failed twice —
    // the snapshot may be re-restored once at the next boot.
    if (g_civInvalidateFailures > 0) {
        LogCat(buf, len, cap, "  civ invalidate failed count=");
        LogNum(buf, len, cap, g_civInvalidateFailures);
        LogCat(buf, len, cap, "\n");
    }
    // Civilian face events (published by the face
    // capture/restore helpers, EUP Stage 2): one line per
    // restore / skip / log-only save failure.
    if (g_faceLogCount > 0) {
        const int32_t start =
            (g_faceLogHead + kFaceLogEntries - g_faceLogCount) %
            kFaceLogEntries;
        for (int32_t i = 0; i < g_faceLogCount; ++i) {
            LogCat(buf, len, cap,
                   g_faceLog[(start + i) % kFaceLogEntries]);
            LogCat(buf, len, cap, "\n");
        }
    }
    // Headlight fires (published by the headlight section):
    // one line per tap/hold fire.
    if (g_hlLogCount > 0) {
        const int32_t start =
            (g_hlLogHead + kHlLogEntries - g_hlLogCount) %
            kHlLogEntries;
        for (int32_t i = 0; i < g_hlLogCount; ++i) {
            LogCat(buf, len, cap,
                   g_hlLog[(start + i) % kHlLogEntries]);
            LogCat(buf, len, cap, "\n");
        }
    }
    (void)scriptSaveFile("stations.txt", buf, size_t(len));
}
// Immediate save for session boundaries (called from the duty
// transitions and the DLS instance shutdown): bypasses the
// Run() throttle so the lines a boundary just produced are
// durable NOW — the log's tail is never held hostage to the
// 1 s coalesce. Re-arms the throttle from the flush, so a
// boundary inside a burst still leaves the next regular save a
// full interval out.
void StationLogFlush() {
    if (!g_stationLogDirty) return;
    g_stationLogDirty = false;
    g_stationLogLastSaveAt = uint32_t(MISC::GET_GAME_TIMER());
    SaveStationLog();
}

// ---------- station map blips -------------------------------------------------
// One map blip per police station — all 11 rows of kStations, at the
// table Position, named from the table. Sprite 60 is the game's
// police-station blip sprite, colour 3 is BLIP_COLOUR_BLUE (dev_ng
// commands_hud.sch), display 4 is BLIP_DISPLAY DISPLAY_BOTH (frontend
// map + minimap), and short range is ON (StarkillerVv, 2026-10-17):
// with short range OFF the blips edge-clamped along the minimap
// border from across the map; ON keeps them on the frontend map
// from anywhere while the minimap only shows them in range.
//
// History (hardware, 2026-10-17): the first version created the blips
// exactly once, on the first player-ready tick — which is the very
// tick MrpdIplTick fires DLC::ON_ENTER_MP (both ticks run back to
// back in the Run loop). The MP transition resets the script/HUD
// world around the fresh blips and took them with it; the one-shot
// flag then guaranteed they never came back. No station blips, ever.
// This section is a keeper instead: handles are stored per station
// and re-verified every ~2 s. Nothing is created until the MP step
// has been attempted (g_mrpdMpEntered — set, ran or skipped) AND the
// player ped exists; after that, any stored handle that reads 0 or
// fails DOES_BLIP_EXIST is (re)created with the full property set.
// The plugin never removes the blips — the keeper only ever replaces
// ones the game took away, so a later HUD/session reset (another
// transition, a death/respawn cycle) heals itself within one pass.
//
// Sprite verification (same hardware round): an LSIA pause-map
// screenshot showed one of our blips alive but rendered as the
// default "Point Of Interest" pin, with no "Police Station" entry
// in the map legend — the blips exist, but the sprite does not
// stick. So creation and every keeper pass now (a) capture the
// SET_BLIP_SPRITE invoke status via getNativeCallStatus() and
// (b) read the sprite back with GET_BLIP_SPRITE, both recorded in
// g_stationBlipDiag (declared with the log code above) and written
// to stations.txt. The keeper also RE-ASSERTS sprite and colour on
// blips that already exist — existence alone is no longer the whole
// health check, since a blip can survive with its sprite wiped back
// to the default. The SET_BLIP_SPRITE wrapper itself was audited in
// include/natives.h: SET_BLIP_SPRITE(Blip, int32_t) invoking the SDK
// Switch hash 0x1a5b5ba56167d412 with (blip, sprite) in that order —
// name, hash and argument order all correct, and a direct
// ScriptHook::invoke fallback would be the identical call, so the
// readback/status pair is the instrument that discriminates the
// remaining causes (call rejected vs call accepted but sprite 60
// refused by this build).
//
// Every call sits behind a one-time nativeIsAvailable probe, like the
// other sections: without ADD_BLIP_FOR_COORD nothing is attempted;
// without DOES_BLIP_EXIST a created handle is trusted (it could not
// be re-verified, and re-creating blindly every pass would duplicate);
// without GET_BLIP_SPRITE the readback stays "never read"; a missing
// property/name setter just leaves the bare blip — the station still
// shows on the map, only less decorated.

constexpr uint64_t kHashAddBlipForCoord = 0xc5b823372b67998aULL;
constexpr uint64_t kHashDoesBlipExist = 0x12dd4a0b247d9b4dULL;
constexpr uint64_t kHashSetBlipSprite = 0x1a5b5ba56167d412ULL;
constexpr uint64_t kHashGetBlipSprite = 0xf33cd92713fc4e3aULL;
constexpr uint64_t kHashSetBlipColour = 0xa582ee8380437b1bULL;
constexpr uint64_t kHashSetBlipDisplay = 0x94c2f928b167aa54ULL;
constexpr uint64_t kHashSetBlipShortRange = 0xa241a7085a493f20ULL;
constexpr uint64_t kHashBlipNameBegin = 0xb6ad9f9931d821caULL;
constexpr uint64_t kHashBlipNameText = 0x76db21247ae4e4e2ULL;
constexpr uint64_t kHashBlipNameEnd = 0xa630bf119308f2f4ULL;
constexpr int32_t kStationBlipSprite = 60;  // police station
constexpr int32_t kStationBlipColour = 3;   // BLIP_COLOUR_BLUE
// Blip variety (2026-11-14): Bolingbroke (kStations[10], the
// "prison" row) keeps the badge but wears it in grey — no
// prison sprite exists in the catalogue, and the grey badge
// reads "penitentiary, not a public station" while staying in
// the family.
constexpr int32_t kBolingbrokeStation = 10;
constexpr int32_t kBolingbrokeBlipColour = 55; // BLIP_COLOUR_GREY
int32_t StationBlipColourFor(int32_t i) {
    return i == kBolingbrokeStation ? kBolingbrokeBlipColour
                                    : kStationBlipColour;
}
// g_stationBlips / g_stationBlipDiag / kStationCount are declared
// with the station-log code above SaveStationLog (the log reads them).
int32_t g_stationBlipsLastCheck = 0; // game timer of the last pass

StationBlipNatives g_stationBlipNat;

void ProbeStationBlipNatives() {
    if (g_stationBlipNat.probed) return;
    g_stationBlipNat.probed = true;
    g_stationBlipNat.add = nativeIsAvailable(kHashAddBlipForCoord);
    g_stationBlipNat.exists = nativeIsAvailable(kHashDoesBlipExist);
    g_stationBlipNat.sprite = nativeIsAvailable(kHashSetBlipSprite);
    g_stationBlipNat.getSprite = nativeIsAvailable(kHashGetBlipSprite);
    g_stationBlipNat.colour = nativeIsAvailable(kHashSetBlipColour);
    g_stationBlipNat.display = nativeIsAvailable(kHashSetBlipDisplay);
    g_stationBlipNat.shortRange =
        nativeIsAvailable(kHashSetBlipShortRange);
    g_stationBlipNat.name = nativeIsAvailable(kHashBlipNameBegin) &&
                            nativeIsAvailable(kHashBlipNameText) &&
                            nativeIsAvailable(kHashBlipNameEnd);
}

// Set station i's sprite on `blip`, recording the invoke status and
// the GET_BLIP_SPRITE readback in the diag. Marks the station log
// dirty when either value changes, so stations.txt always carries
// the latest truth without being rewritten every pass.
void ApplyStationBlipSprite(int32_t i, Blip blip) {
    const StationBlipNatives& n = g_stationBlipNat;
    StationBlipDiag& d = g_stationBlipDiag[i];
    bool changed = false;
    if (n.sprite) {
        HUD::SET_BLIP_SPRITE(blip, kStationBlipSprite);
        const int32_t status = int32_t(getNativeCallStatus());
        if (status != d.spriteStatus) {
            d.spriteStatus = status;
            changed = true;
        }
    }
    if (n.getSprite) {
        const int32_t read = HUD::GET_BLIP_SPRITE(blip);
        if (read != d.spriteRead) {
            d.spriteRead = read;
            changed = true;
        }
    }
    if (changed) g_stationLogDirty = true;
}

// Create station i's blip with the full property set and store the
// handle. A 0 return from ADD_BLIP_FOR_COORD leaves the slot at 0 so
// the next keeper pass retries.
void CreateStationBlip(int32_t i) {
    const StationBlipNatives& n = g_stationBlipNat;
    const StationDef& st = kStations[i];
    const Blip blip = HUD::ADD_BLIP_FOR_COORD(MakeVec(st.x, st.y, st.z));
    if (blip == 0) return;
    ApplyStationBlipSprite(i, blip);
    if (n.colour) HUD::SET_BLIP_COLOUR(blip, StationBlipColourFor(i));
    if (n.display) HUD::SET_BLIP_DISPLAY(blip, kStationBlipDisplay);
    if (n.shortRange) HUD::SET_BLIP_AS_SHORT_RANGE(blip, true);
    if (n.name) {
        HUD::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
        HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(st.name);
        HUD::END_TEXT_COMMAND_SET_BLIP_NAME(blip);
    }
    g_stationBlips[i] = blip;
    BlipGraveyardForget(blip);
    g_stationLogDirty = true;
}

void StationBlipsTick() {
    // Wait out the MP step: creating blips in the ON_ENTER_MP window
    // is how the first version lost them. g_mrpdMpEntered is set by
    // MrpdIplTick whether the call ran or was skipped/unavailable.
    if (!g_mrpdMpEntered) return;
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    ProbeStationBlipNatives();
    const StationBlipNatives& n = g_stationBlipNat;
    if (!n.add) return;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (g_stationBlipsLastCheck != 0 &&
        now - g_stationBlipsLastCheck < kStationBlipCheckMs)
        return;
    g_stationBlipsLastCheck = now;
    for (int32_t i = 0; i < kStationCount; ++i) {
        const StationDef& st = kStations[i];
        if (st.x == 0.0f && st.y == 0.0f && st.z == 0.0f) continue;
        Blip& handle = g_stationBlips[i];
        if (handle != 0) {
            // Still there? Without DOES_BLIP_EXIST the handle is
            // trusted — re-creating blind would duplicate it.
            if (!n.exists || HUD::DOES_BLIP_EXIST(handle)) {
                // Alive — but keep its face on: re-assert sprite
                // and colour in case the game wiped them back to
                // defaults without deleting the blip.
                ApplyStationBlipSprite(i, handle);
                if (n.colour)
                    HUD::SET_BLIP_COLOUR(handle,
                                         StationBlipColourFor(i));
                if (n.display)
                    HUD::SET_BLIP_DISPLAY(handle, kStationBlipDisplay);
                if (n.shortRange)
                    HUD::SET_BLIP_AS_SHORT_RANGE(handle, true);
                if (n.name) {
                    HUD::BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
                    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(
                        st.name);
                    HUD::END_TEXT_COMMAND_SET_BLIP_NAME(handle);
                }
                continue;
            }
            handle = 0; // the game took it; fall through and replace
        }
        CreateStationBlip(i);
    }
}

// ---------- MRPD wanted-free zone ---------------------------------------------
// StarkillerVv (2026-10-17): "When mod is loaded, even off duty,
// shouldn't be wanted anywhere inside mrpd." While the player is inside
// MRPD (Mission Row — kStations[4], "downtownInterior") they can never
// be wanted, in ANY duty state, for as long as the mod is loaded. The
// zone is a 2D radius so the roof and garage levels count, and while
// the player is inside, this logic owns max-wanted / police-ignore.
//
// Interaction with the duty machine (checked 2026-10-17): the duty
// code writes the same natives at its transitions — FinishDutyOn sets
// MAX 0 + IGNORE on (its global on-duty suppression), FinishRestore /
// FinishDutyOffFallback restore MAX 5 + IGNORE off (vanilla). Going
// on duty inside the zone writes values identical to the zone's, so
// there is no fight; going OFF duty inside the zone lands vanilla
// values on a player still standing in MRPD, which the ~500 ms
// re-assert below repairs (the zone owns the inside state). On EXIT
// the zone restores the baseline the player would have without it:
// off duty = vanilla (MAX 5, IGNORE off); on duty = the duty
// machine's suppression stays in force (MAX 0, IGNORE on), so walking
// out of MRPD mid-shift does not strip on-duty suppression. Zone
// membership is purely positional (g_mrpdZoneInside), so the two
// systems can never desync the flag itself.
//
// Every native was verified in Bap's include/natives.h (hashes in the
// constants) and is guarded by a one-time nativeIsAvailable probe, like
// the other sections: a native the runtime does not register skips its
// call silently instead of breaking the tick.

constexpr float kMrpdZoneRadius = 65.0f; // 2D metres around MRPD, tunable
constexpr int32_t kMrpdZoneStation = 4;  // kStations: downtownInterior
constexpr int32_t kMrpdZoneReassertMs = 500;
constexpr uint64_t kHashSetPlayerWantedLevel = 0xbcd99b4edae55be6ULL;
constexpr uint64_t kHashClearPlayerWantedLevel = 0xba5d7196eacb9282ULL;
constexpr uint64_t kHashGetPlayerWantedLevel = 0xc378b7f0d175a5b0ULL;
constexpr uint64_t kHashSetMaxWantedLevel = 0xc0f70a3cdec87eceULL;
constexpr uint64_t kHashSetPoliceIgnorePlayer = 0xb5b3aae149fc278dULL;

struct MrpdWantedNatives {
    bool probed = false;
    bool setWanted = false;
    bool clearWanted = false;
    bool getWanted = false;
    bool setMax = false;
    bool setIgnore = false;
};
MrpdWantedNatives g_mrpdWantedNat;
bool g_mrpdZoneInside = false;
int32_t g_mrpdZoneLastAssert = 0; // game timer of the last re-assert

void ProbeMrpdWantedNatives() {
    if (g_mrpdWantedNat.probed) return;
    g_mrpdWantedNat.probed = true;
    g_mrpdWantedNat.setWanted =
        nativeIsAvailable(kHashSetPlayerWantedLevel);
    g_mrpdWantedNat.clearWanted =
        nativeIsAvailable(kHashClearPlayerWantedLevel);
    g_mrpdWantedNat.getWanted =
        nativeIsAvailable(kHashGetPlayerWantedLevel);
    g_mrpdWantedNat.setMax = nativeIsAvailable(kHashSetMaxWantedLevel);
    g_mrpdWantedNat.setIgnore =
        nativeIsAvailable(kHashSetPoliceIgnorePlayer);
}

void MrpdZoneClearWanted() {
    const auto player = PLAYER::PLAYER_ID();
    if (g_mrpdWantedNat.setWanted)
        PLAYER::SET_PLAYER_WANTED_LEVEL(player, 0, false);
    if (g_mrpdWantedNat.clearWanted)
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
}

void MrpdWantedTick() {
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    ProbeMrpdWantedNatives();
    const MrpdWantedNatives& n = g_mrpdWantedNat;
    const auto player = PLAYER::PLAYER_ID();
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
    const float dx = pos.x - kStations[kMrpdZoneStation].x;
    const float dy = pos.y - kStations[kMrpdZoneStation].y;
    const bool inside =
        dx * dx + dy * dy <= kMrpdZoneRadius * kMrpdZoneRadius;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (inside && !g_mrpdZoneInside) {
        // ENTER: cap the wanted level at 0, drop any current stars,
        // and have the police ignore the player while inside.
        g_mrpdZoneInside = true;
        if (n.setMax) PLAYER::SET_MAX_WANTED_LEVEL(0);
        MrpdZoneClearWanted();
        if (n.setIgnore) PLAYER::SET_POLICE_IGNORE_PLAYER(player, true);
        g_mrpdZoneLastAssert = now;
        return;
    }
    if (!inside) {
        if (g_mrpdZoneInside) {
            // EXIT: restore the no-zone baseline — vanilla off duty;
            // on duty the duty machine's suppression is the baseline,
            // so re-apply its values (see the section comment).
            g_mrpdZoneInside = false;
            if (g_core.onDuty) {
                if (n.setMax) PLAYER::SET_MAX_WANTED_LEVEL(0);
                if (n.setIgnore)
                    PLAYER::SET_POLICE_IGNORE_PLAYER(player, true);
            } else {
                if (n.setMax) PLAYER::SET_MAX_WANTED_LEVEL(5);
                if (n.setIgnore)
                    PLAYER::SET_POLICE_IGNORE_PLAYER(player, false);
            }
        }
        return;
    }
    // INSIDE: re-assert cheaply (~every 500 ms). The zone owns
    // max/ignore while inside, so re-apply them alongside the wanted
    // clear — a duty transition inside the zone (FinishRestore lands
    // vanilla values) is repaired here within half a second.
    if (now - g_mrpdZoneLastAssert < kMrpdZoneReassertMs) return;
    g_mrpdZoneLastAssert = now;
    if (n.setMax) PLAYER::SET_MAX_WANTED_LEVEL(0);
    if (n.setIgnore) PLAYER::SET_POLICE_IGNORE_PLAYER(player, true);
    if (n.getWanted) {
        if (PLAYER::GET_PLAYER_WANTED_LEVEL(player) > 0)
            MrpdZoneClearWanted();
    } else {
        MrpdZoneClearWanted(); // no getter registered: clear anyway
    }
}

// ----- station garages (LSPDFR-style) ---------------------------------------------
constexpr float kGarageRange = 12.0f;     // 3D zone radius (garages sit
                                          // below/inside the stations)

// Phase 4 note: this section used to carry the Garage PAGE — the
// original the original LSPDNX's flat 14-car patrol roster behind a
// menu page with Take/Store rows. The vehicle selection SCENE
// (Phase 4 section, PHASE4-DUTYFLOW.md) replaced it whole: the
// scene cycles the agency's own duty-selection list at the same
// spawn pad, on a scripted camera. What survives here is the
// machinery the scene stands on — the zone test, the spawn
// position resolution, the showroom preview's staged loads, the
// claim, and the staged Take spawn with its one tracked vehicle.
// The page's Store row has no scene counterpart: the tracked
// vehicle rules are unchanged (one LSPDNX vehicle; taking another
// retires it), and going off duty never depended on storing.

GarageState g_garage;

// Garage anchor: the station's GaragePosition; sandy/paleto carry only a
// spawn position in the decomp data, so the zone falls back to it.
bool StationGaragePos(const StationDef& s, float& x, float& y, float& z) {
    if (s.garageX != 0.0f || s.garageY != 0.0f || s.garageZ != 0.0f) {
        x = s.garageX;
        y = s.garageY;
        z = s.garageZ;
        return true;
    }
    if (s.spawnX != 0.0f || s.spawnY != 0.0f || s.spawnZ != 0.0f) {
        x = s.spawnX;
        y = s.spawnY;
        z = s.spawnZ;
        return true;
    }
    return false;
}
bool GarageZoneStation(int32_t& stationOut) {
    Ped ped = 0;
    if (!PlayerReady(ped)) return false;
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
    for (int32_t i = 0; i < 11; ++i) {
        float gx, gy, gz;
        if (!StationGaragePos(kStations[i], gx, gy, gz)) continue;
        if (Dist3Sq(pos, gx, gy, gz) <= kGarageRange * kGarageRange) {
            stationOut = i;
            return true;
        }
    }
    return false;
}

// The station's vehicle spawn position: its GarageSpawnPosition, or
// the garage anchor when the decomp data carries no spawn position
// (sandy/paleto). Shared by Take spawns and the roster preview.
void GarageSpawnPos(const StationDef& s, float& sx, float& sy, float& sz,
                    float& hd) {
    sx = s.spawnX;
    sy = s.spawnY;
    sz = s.spawnZ;
    hd = s.spawnHeading;
    if (sx == 0.0f && sy == 0.0f && sz == 0.0f) {
        sx = s.garageX;
        sy = s.garageY;
        sz = s.garageZ;
        hd = s.heading;
    }
}

// ----- garage preview ---------------------------------------------------
// While the vehicle selection scene (Phase 4) rests on a vehicle,
// that model stands at the station's spawn position as a showroom
// car: engine off, frozen in place, doors locked. The preview
// exists ONLY in that state — GaragePreviewTick reconciles the
// desired state (SceneWantedPreview) every tick, so every exit
// path (scene close, duty change) deletes it. Cycling uses a
// DEFERRED SWAP: the standing preview is deleted only when the
// newly selected model has loaded, and the replacement is
// created in that same tick (StarkillerVv, 2026-10-19: deleting
// up front left the bay empty and the panel without its Extra
// rows for the whole load, so the menu visibly closed and
// reopened on every car switch — it now simply stays open).
// The swap's completion tick is also where the selector's
// panel HEIGHT LATCH does its work (SceneLatchArm /
// SceneLatchComplete / SceneLatchTick, Phase 4 section): the
// panel is laid out with the standing preview's extra count
// from the moment a load arms until the tick after the swap,
// so switching between cars with different extra counts
// never steps the panel's bottom edge mid-switch.
// Model loads use the same staged REQUEST_MODEL + deadline
// discipline as Take; a model that fails to load drops the stale
// preview with it and the scene marks the entry unavailable.
// Confirm on the shown vehicle CLAIMS the preview (see
// GarageClaimPreview) instead of spawning a second copy.
void GarageDeletePreview() {
    if (g_garage.previewStage == 1 && g_garage.previewWantModel)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_garage.previewWantModel);
    if (g_garage.preview) {
        Vehicle pv = g_garage.preview;
        if (g_p2n.delVeh) ENTITY::DELETE_VEHICLE(&pv);
        g_garage.preview = 0;
    }
    g_garage.previewModel = 0;
    g_garage.previewStation = -1;
    g_garage.previewStage = 0;
    g_garage.previewWantModel = 0;
    g_garage.previewWantStation = -1;
    g_garage.previewBlocked = false;
}
// Hand the preview entity to the player as the tracked LSPDNX vehicle:
// unfreeze, unlock, plate it, retire the previous LSPDNX vehicle —
// exactly Take's end state, without a delete + respawn of the same car
// at the same spot.
void GarageClaimPreview() {
    Vehicle nv = g_garage.preview;
    const uint32_t model = g_garage.previewModel;
    // A deferred swap can be in flight (stage 1, replacement
    // model requested) while the standing preview is claimed:
    // release that load exactly as GarageDeletePreview does
    // before the fields are zeroed (audit J-06).
    if (g_garage.previewStage == 1 && g_garage.previewWantModel)
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
            g_garage.previewWantModel);
    g_garage.preview = 0;
    g_garage.previewModel = 0;
    g_garage.previewStation = -1;
    g_garage.previewStage = 0;
    g_garage.previewWantModel = 0;
    g_garage.previewWantStation = -1;
    if (g_p2n.freezePos) ENTITY::FREEZE_ENTITY_POSITION(nv, false);
    if (g_p2n.doorsLocked)
        VEHICLE::SET_VEHICLE_DOORS_LOCKED(nv, 1); // VEHICLELOCK_UNLOCKED
    if (g_p2n.plate) VEHICLE::SET_VEHICLE_NUMBER_PLATE_TEXT(nv, "LSPDNX");
    if (g_garage.vehicle && g_garage.vehicle != nv &&
        ENTITY::DOES_ENTITY_EXIST(g_garage.vehicle)) {
        Vehicle old = g_garage.vehicle;
        if (g_dls.veh == old) DlsShutdownInstance(g_dls);
        if (g_p2n.delVeh) ENTITY::DELETE_VEHICLE(&old);
    }
    g_garage.vehicle = nv;
    g_garage.model = model;
    StrBuf m;
    m.Add("LSPDNX: ");
    const char* n = VehicleModelName(model);
    m.Add(n ? n : "Vehicle");
    m.Add(" ready");
    Notify(m.buf);
}
void GaragePreviewTick() {
    // The height latch's release runs first, every tick: a latch
    // held for a swap's completion draw is dropped here on the
    // following tick, before anything below reconciles (and
    // possibly re-arms against the now-standing preview).
    SceneLatchTick();
    // A duty edge drops the preview as well: a shift change must never
    // leave a showroom car behind.
    if (g_core.onDuty != g_garage.lastOnDuty) {
        g_garage.lastOnDuty = g_core.onDuty;
        GarageDeletePreview();
    }
    if (g_garage.preview && !ENTITY::DOES_ENTITY_EXIST(g_garage.preview)) {
        g_garage.preview = 0;
        g_garage.previewModel = 0;
        g_garage.previewStation = -1;
    }
    // Desired state: the vehicle selection scene is open and
    // resting on a vehicle (SceneWantedPreview, Phase 4 section).
    uint32_t wantModel = 0;
    int32_t wantStation = -1;
    SceneWantedPreview(wantModel, wantStation);
    if (!wantModel) {
        GarageDeletePreview();
        return;
    }
    // A Take load is in flight for this spot: it lands as the tracked
    // vehicle, so don't race it with a preview of the same pad.
    if (g_garage.spawnStage == 1) return;
    if (g_garage.previewStage == 1) {
        if (wantModel != g_garage.previewWantModel ||
            wantStation != g_garage.previewWantStation) {
            // Highlight moved mid-load: abandon the load and
            // re-arm below. The STANDING preview (if any) is NOT
            // deleted — it keeps the panel whole until the new
            // model is in hand (the deferred swap, below).
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                g_garage.previewWantModel);
            g_garage.previewStage = 0;
            g_garage.previewWantModel = 0;
            g_garage.previewBlocked = false;
        } else {
            if (!STREAMING::HAS_MODEL_LOADED(wantModel)) {
                if (MISC::GET_GAME_TIMER() > g_garage.previewDeadline) {
                    g_garage.previewStage = 0;
                    g_garage.previewBlocked = true;
                    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(wantModel);
                    // The load failed: the wanted car will not
                    // stand here, so the stale preview goes too —
                    // the panel's "(unavailable)" is the honest
                    // state. (The want fields are restored after
                    // the delete: the blocked check below keys on
                    // them.)
                    const uint32_t failedModel = wantModel;
                    const int32_t failedStation = wantStation;
                    GarageDeletePreview();
                    g_garage.previewWantModel = failedModel;
                    g_garage.previewWantStation = failedStation;
                    g_garage.previewBlocked = true;
                    // The failure path keeps its shipped shape
                    // exactly: preview dropped, panel honestly
                    // shrinks to its base rows — the height
                    // latch must not hold a height for a car
                    // that is not coming.
                    SceneLatchRelease();
                }
                return;
            }
            g_garage.previewStage = 0;
            // The swap lands on THIS tick's draw: hold the
            // height latch for that one draw, so the panel the
            // player sees complete the switch is still laid out
            // at the old car's height (SceneLatchTick releases
            // it on the next tick).
            SceneLatchComplete();
            // Deferred swap: the new model is in hand — only NOW
            // does the standing preview go, replaced by the new
            // car in this same tick, so the selector's panel
            // never loses its preview (and its Extra rows) across
            // a car switch. The want fields are restored after
            // the delete for the creation block's blocked exit.
            GarageDeletePreview();
            g_garage.previewWantModel = wantModel;
            g_garage.previewWantStation = wantStation;
            const StationDef& s = kStations[wantStation];
            float sx, sy, sz, hd;
            GarageSpawnPos(s, sx, sy, sz, hd);
            // Never stack the preview onto the tracked LSPDNX vehicle
            // if it is sitting on the spawn pad.
            bool padBusy = false;
            if (g_garage.vehicle &&
                ENTITY::DOES_ENTITY_EXIST(g_garage.vehicle)) {
                const Vector3 vp =
                    ENTITY::GET_ENTITY_COORDS(g_garage.vehicle, true);
                padBusy = Dist3Sq(vp, sx, sy, sz) <= 36.0f; // 6 m
            }
            Vehicle pv = 0;
            if (!padBusy)
                pv = VEHICLE::CREATE_VEHICLE(wantModel, MakeVec(sx, sy, sz),
                                             hd, false, false, false);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(wantModel);
            if (!pv) {
                g_garage.previewBlocked = true;
                // No swap happened after all: undo the
                // completion hold so the panel shrinks to its
                // honest "(unavailable)" shape on this very
                // draw, exactly as before the latch.
                SceneLatchRelease();
                return;
            }
            if (g_p2n.groundVeh)
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(pv, 5.0f);
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(pv, true, true);
            if (g_p2n.engineOn)
                VEHICLE::SET_VEHICLE_ENGINE_ON(pv, false, true, false);
            if (g_p2n.doorsLocked)
                VEHICLE::SET_VEHICLE_DOORS_LOCKED(pv, 2); // VEHICLELOCK_LOCKED
            if (g_p2n.freezePos) ENTITY::FREEZE_ENTITY_POSITION(pv, true);
            g_garage.preview = pv;
            g_garage.previewModel = wantModel;
            g_garage.previewStation = wantStation;
            // A fresh preview stands CLEAN (the selector's cars
            // spawn washed) and in its factory colours: capture
            // that pair now, before the scene's colour tick can
            // paint over it — the Color row's Default stop
            // restores exactly this pair.
            SceneWashVehicle(pv);
            SceneCaptureFactory(pv);
            return;
        }
    }
    if (g_garage.preview) {
        if (g_garage.previewModel == wantModel &&
            g_garage.previewStation == wantStation) {
            // Already showing the highlighted car; a stale block
            // recorded against another highlight does not apply.
            g_garage.previewBlocked = false;
            return;
        }
        // A different car is highlighted: the standing preview
        // STAYS (deferred swap — see the completion branch
        // above) while the new model's load is armed below.
    }
    if (g_garage.previewBlocked &&
        g_garage.previewWantModel == wantModel &&
        g_garage.previewWantStation == wantStation)
        return; // this highlight gets no preview until it changes
    if (!g_p2n.createVeh) {
        g_garage.previewWantModel = wantModel;
        g_garage.previewWantStation = wantStation;
        g_garage.previewBlocked = true;
        return;
    }
    g_garage.previewWantModel = wantModel;
    g_garage.previewWantStation = wantStation;
    g_garage.previewBlocked = false;
    // Arm the height latch on the STANDING preview's extra
    // count (0 when none stands yet): the panel keeps that
    // height through the whole load and the swap's completion
    // draw. A mid-load re-highlight lands here again after the
    // abandon above, so the latch always follows the preview
    // actually standing — never an abandoned load's count.
    SceneLatchArm();
    g_garage.previewStage = 1;
    g_garage.previewDeadline = MISC::GET_GAME_TIMER() + 5000;
    STREAMING::REQUEST_MODEL(wantModel);
}
void GarageRequestSpawn(uint32_t model, int32_t station) {
    if (!g_p2n.createVeh) {
        Notify("LSPDNX: Garage unavailable (vehicle native missing)");
        return;
    }
    g_garage.pendingModel = model;
    g_garage.pendingStation = station;
    g_garage.spawnStage = 1;
    g_garage.deadline = MISC::GET_GAME_TIMER() + 5000;
    STREAMING::REQUEST_MODEL(model);
}
void GarageTick() {
    ProbePhase2Natives();
    if (g_garage.vehicle && !ENTITY::DOES_ENTITY_EXIST(g_garage.vehicle)) {
        g_garage.vehicle = 0;
        g_garage.model = 0;
    }
    GaragePreviewTick();
    if (g_garage.spawnStage != 1) return;
    const uint32_t model = g_garage.pendingModel;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (!STREAMING::HAS_MODEL_LOADED(model)) {
        if (now > g_garage.deadline) {
            g_garage.spawnStage = 0;
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
            Notify("LSPDNX: Vehicle failed to load");
        }
        return;
    }
    g_garage.spawnStage = 0;
    const StationDef& s = kStations[g_garage.pendingStation];
    float sx, sy, sz, hd;
    GarageSpawnPos(s, sx, sy, sz, hd);
    Vehicle nv = VEHICLE::CREATE_VEHICLE(model, MakeVec(sx, sy, sz), hd,
                                         false, false, false);
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
    if (!nv) {
        Notify("LSPDNX: Vehicle spawn failed");
        return;
    }
    if (g_p2n.groundVeh) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(nv, 5.0f);
    if (g_p2n.mission) ENTITY::SET_ENTITY_AS_MISSION_ENTITY(nv, true, true);
    if (g_p2n.plate) VEHICLE::SET_VEHICLE_NUMBER_PLATE_TEXT(nv, "LSPDNX");
    if (g_garage.vehicle && g_garage.vehicle != nv &&
        ENTITY::DOES_ENTITY_EXIST(g_garage.vehicle)) {
        Vehicle old = g_garage.vehicle;
        if (g_dls.veh == old) DlsShutdownInstance(g_dls);
        if (g_p2n.delVeh) ENTITY::DELETE_VEHICLE(&old);
    }
    g_garage.vehicle = nv;
    g_garage.model = model;
    StrBuf m;
    m.Add("LSPDNX: ");
    const char* n = VehicleModelName(model);
    m.Add(n ? n : "Vehicle");
    m.Add(" ready");
    Notify(m.buf);
}

// ----- Phase 4: the LSPDFR duty flow -------------------------------------------
// PHASE4-DUTYFLOW.md documents the whole flow. In short: duty
// changes happen ONLY at a station's duty point (kDutyPoints) —
// the marker draws, the prompt shows within 2 m, and D-pad Right
// (the mod's interact press; the brief's Context/E was swapped to
// Right on StarkillerVv's 2026-10-18 correction) opens the Police
// Locker (menu page 0, family 4 — a family of one since the
// Character page retired) — the locker room's own independent
// menu, same discipline as the stop menus: context-opened,
// closes to the game, closes outright when its context dies.
// The locker is a POSED SCENE: the player ped staged at the
// point under a scripted camera, every row re-dressing him live
// (Outfit + Last Duty Outfit + the six uniform sliders — Head /
// Arms / Accessories / Gear / Insignia / Props — the restored
// ORIGINAL LSPDNX uniform selection, §2.3, with Top applied by
// the dress rule rather than a row; Inventory — EVERY agency's
// loadouts incl. Random; Confirm saves the selection and
// starts the shift). The Agency and Character rows are gone
// (StarkillerVv, 2026-10-19): the agency is standing state the
// locker no longer changes, and the 36 named presets' table
// stays as data only. The LSPDFR outfit catalog stays removed
// (2026-10-19, parked) and the LXP5 store stays dormant: the
// restored selection is the original-era one, which persisted
// nothing — the worn look's LXP13 record (Last Duty Outfit) is
// the one deliberate addition. The vehicle selection scene below replaces
// the Garage page at the same stations: a scripted camera on
// the station's Cam offsets, the agency's own duty-selection
// vehicles cycled by display name, extras configured on the
// live preview, confirm delivers the car in the bay.

// StopPadJust lives in the Phase 3 section (after this one): the
// on-foot D-pad edge read — groups 0 and 2, normal + disabled. The
// flow's prompts ride it verbatim.
bool StopPadJust(int32_t control);

// Marker constants, values identical to the Phase 3 section's
// kMarkerPillarType / kStopMarkerRotOrder (defined there, after
// this section): MARKER_CYLINDER and EULER_YXZ in dev_ng.
constexpr int32_t kDutyMarkerType = 1;
constexpr int32_t kDutyMarkerRotOrder = 2;
// The cylinder's grounding (StarkillerVv, 2026-10-19 — his
// second marker correction: at the point's own z the base
// still floated). MARKER_CYLINDER does NOT rest its base on
// the drawn z: the volume renders a half-height ABOVE it —
// for scale height h the geometry spans [z + h/2, z + 3h/2],
// so drawing at the floor z leaves the base hovering h/2
// over the floor. Every proven ground-marker draw carries
// the same correction: LSPDFR's own marker helper draws at
// position.Z - 1.0 (0.4.9 decomp, its marker class) against
// heights of 0.35..1.7, and the community ground-marker
// convention is z - 1 at h = 1 — both are the half-height
// drop plus a small sink margin. Here the drop is exact:
// drawn at p.z - h/2, so the base rests ON the point's z
// (MRPD: drawn 28.89, base 30.69, top 34.29).
constexpr float kDutyMarkerScaleZ = 3.6f;

// ----- duty-flow / scene natives (probed lazily) ------------------------------
struct DutyNat {
    bool probed = false;
    // marker (shared hash with the stop section's). The
    // help-text pair (BEGIN/END_TEXT_COMMAND_DISPLAY_HELP)
    // is GONE (2026-11-15, helptext inventory D2): the
    // game's own help bar is dead — zero call sites — and
    // the flags those probes wrote were never read anywhere.
    uint64_t drawMarker = 0;
    // scripted camera (the locker's LSPDFR rig: set once at
    // open — FOV / coord / fixed rotation / one shake; the
    // offset probe composes the position in the ped's frame)
    uint64_t createCam = 0, destroyCam = 0, setCamActive = 0,
             setCamCoord = 0, setCamRot = 0, setCamFov = 0,
             shakeCam = 0, getOffset = 0, renderCams = 0;
    // livery
    uint64_t setLivery = 0, getLivery = 0, liveryCount = 0;
    // vehicle mods (the selector's level-4 spawn spec)
    uint64_t setModKit = 0, setMod = 0, numMods = 0;
    // vehicle colours (the selector's Color row)
    uint64_t setColours = 0, getColours = 0;
    // the wash pair (the selector's cleaned spawns — the same
    // two calls the custody booking hand-over uses)
    uint64_t setFixed = 0, setDirt = 0;
    // uniform clamp counts (the restored LSPDNX selection's
    // live-count clamps: CharApplySlot / CharSlotLiveCount)
    uint64_t numDraw = 0, numTex = 0, numPropDraw = 0,
             numPropTex = 0;
    // locker staging (the player ped posed at the duty point)
    uint64_t freezePos = 0, setCoords = 0, setHeading = 0;
} g_dutyNat;

void ProbeDutyNatives() {
    if (g_dutyNat.probed) return;
    g_dutyNat.probed = true;
    // ProbeStopNatives' shape: availability flags only, no log.
    auto probe = [](uint64_t hash) {
        return nativeIsAvailable(hash) ? hash : uint64_t{0};
    };
    g_dutyNat.drawMarker = probe(0x578727d52eacada6ull);
    g_dutyNat.createCam = probe(0xb93a4265cb0f5b1full);
    g_dutyNat.destroyCam = probe(0x588ddcb644c6486aull);
    g_dutyNat.setCamActive = probe(0xdd786b89b15aa63full);
    g_dutyNat.setCamCoord = probe(0xdee4f5f0b93be664ull);
    g_dutyNat.setCamRot = probe(0x93150d31ce38fe75ull);
    g_dutyNat.setCamFov = probe(0x0a18c027350d3c19ull);
    g_dutyNat.shakeCam = probe(0x9bae3263d9b1fcb9ull);
    g_dutyNat.getOffset = probe(0xcacad935c0bee14full);
    g_dutyNat.renderCams = probe(0x850d4ef3d40fb068ull);
    g_dutyNat.setLivery = probe(0xe1f8dbcf9a6e205eull);
    g_dutyNat.getLivery = probe(0x3a5087062a6dbaefull);
    g_dutyNat.liveryCount = probe(0x8f0bc830ffcf7f2aull);
    g_dutyNat.numDraw = probe(0x37684f94e628d1acull);
    g_dutyNat.numTex = probe(0x91e7da9eaffb9499ull);
    g_dutyNat.numPropDraw = probe(0x83174885c2f9e9d2ull);
    g_dutyNat.numPropTex = probe(0x7827f3e641387ab3ull);
    // Locker staging: dev_ng commands_entity.sch:657/881/903,
    // hashes as registered in the SDK's natives.h
    // (FREEZE_ENTITY_POSITION / SET_ENTITY_COORDS /
    // SET_ENTITY_HEADING — all registered:true in the host index).
    g_dutyNat.freezePos = probe(0x5c65dddc219b3aa5ull);
    g_dutyNat.setCoords = probe(0xc64b6e13a6a7f517ull);
    g_dutyNat.setHeading = probe(0xbbf86885619695ceull);
    // Mods: dev_ng commands_vehicle.sch:3657/3740/3767, hashes as
    // registered in the SDK's natives.h (SET_VEHICLE_MOD_KIT /
    // SET_VEHICLE_MOD / GET_NUM_VEHICLE_MODS).
    g_dutyNat.setModKit = probe(0x3c1bce3438ecbfc0ull);
    g_dutyNat.setMod = probe(0x0061b7c9351b41edull);
    g_dutyNat.numMods = probe(0x6b83f5ae0478286full);
    // Colours: dev_ng commands_vehicle.sch:1512, hash as
    // registered in the SDK's natives.h (SET_VEHICLE_COLOURS).
    g_dutyNat.setColours = probe(0x58dafdeb2f46a5eaull);
    // Factory-colour readback: dev_ng commands_vehicle.sch:1496,
    // hash as registered in the SDK's natives.h
    // (GET_VEHICLE_COLOURS).
    g_dutyNat.getColours = probe(0xdca20dba52b32eecull);
    // Wash pair: dev_ng commands_vehicle.sch:3228 / :1924,
    // hashes as registered in the SDK's natives.h
    // (SET_VEHICLE_FIXED / SET_VEHICLE_DIRT_LEVEL) — the custody
    // section probes the same two hashes for its hand-over.
    g_dutyNat.setFixed = probe(0x02443408423266f9ull);
    g_dutyNat.setDirt = probe(0x2ec6505629d78cceull);
}

// The locker-room prompt, same shape as the walk-up prompt
// (a corner hint — see CornerHintPost; the line names the
// input, per the input correction: ~INPUT_FRONTEND_RIGHT~
// is D-pad Right).
void DutyPromptLine(const char* line) { CornerHintPost(line); }

// ----- the duty point prompt + flow opener ----------------------------------------
struct DutyFlowState {
    int32_t station = -1;
} g_dutyFlow;

// Context holds for the rest of the mod: the flow menu's lapse
// rule (4 m hold radius) and the point itself (2 m), both with a
// fresh player read — the Stop*Holds discipline.
bool DutyFlowContextHolds() {
    Ped ped = 0;
    if (!PlayerReady(ped)) return false;
    int32_t st = 0;
    return DutyPointContext(ped, true, kDutyFlowHold, st);
}
bool DutyPointHolds() {
    Ped ped = 0;
    if (!PlayerReady(ped)) return false;
    int32_t st = 0;
    return DutyPointContext(ped, true, kDutyPointRange, st);
}
// ----- the Police Locker scene (Stage 1) --------------------------------------
// LSPDFR's locker (docs/DUTY-FLOW-PREP.md stage 1): the player
// ped POSED at the duty point on its heading, frozen, under a
// scripted camera that faces him; every menu change re-dresses
// him LIVE — Outfit swaps the model to a uniform (Default
// leaves the Inventory pick's loadout ped in charge), the
// sliders redress him in place, Inventory swaps the loadout
// (any agency's; its ped + look; Random rolls once and the
// roll is what Confirm commits), Last Duty Outfit re-wears the
// stored previous shift's look in one press. Face Camera (R3,
// INPUT_LOOK_BEHIND — LSPDFR's own key: GameControl.LookBehind,
// decomp PoliceStationManager) flips the camera to the face
// view. The scene owns the civilian snapshot while it is up:
// captured + saved at open (lockerSnapHeld), consumed by
// duty-on at Confirm, restored + invalidated on every other
// exit — the FinishRestore contract without the duty events.
struct LockerState {
    bool active = false;
    int32_t station = -1;
    Cam cam = 0;
    // The LSPDFR pose (findings §6): the ped stands at the duty
    // point on (duty heading + 180); the camera is set ONCE at
    // open and its position is kept for the Face Camera turn.
    float poseHeading = 0.0f;
    float camX = 0.0f, camY = 0.0f, camZ = 0.0f;
    int32_t invSel = 0;     // FLAT loadout index across every
                            // agency's list; == total means Random
    int32_t invRoll = 0;    // the Random roll (preview == commit)
    bool previewDirty = false;
    uint32_t shownModel = 0;
    uint32_t stageModel = 0; // model whose load we await (0 idle)
    int32_t stageDeadline = 0;
    bool openLanded = false; // the open's default-cop landing
                             // has completed (the open landing
                             // settles unconditionally — see
                             // LockerSceneTick)
    int32_t restoreStage = 0; // 1 = awaiting the civilian model
    int32_t lostAt = 0;
} g_locker;

int32_t LockerAgency() {
    if (g_core.agencyExplicit) return g_core.selAgency;
    const int32_t st = g_locker.station >= 0 ? g_locker.station
                                             : g_dutyFlow.station;
    if (st >= 0 && st < 11) return kStations[st].agency;
    return DisplayAgency();
}
// The Inventory row's list (StarkillerVv, 2026-10-19): EVERY
// agency's loadouts, flattened in agency order — the row is
// no longer scoped to the standing agency. A pick carries its
// owning agency with it (LockerInvAt decomposes a flat
// position) for loadout resolution at Confirm; the shift's
// agency identity stays the standing one.
int32_t LockerInvTotal() {
    int32_t n = 0;
    for (int32_t a = 0; a < 16; ++a) n += kAgencyLoadouts[a].count;
    return n;
}
bool LockerInvAt(int32_t flat, int32_t& agencyOut, int32_t& idxOut) {
    if (flat < 0) return false;
    for (int32_t a = 0; a < 16; ++a) {
        const int32_t c = kAgencyLoadouts[a].count;
        if (flat < c) {
            agencyOut = a;
            idxOut = flat;
            return true;
        }
        flat -= c;
    }
    return false;
}
int32_t LockerInvFlat(int32_t agency, int32_t idx) {
    int32_t n = 0;
    for (int32_t a = 0; a < agency && a < 16; ++a)
        n += kAgencyLoadouts[a].count;
    return n + idx;
}
// The resolved Inventory pick as a flat index (the Random
// roll when Random is dialled in, clamped like-for-like).
int32_t LockerInventoryIdx() {
    const int32_t total = LockerInvTotal();
    if (total <= 0) return 0;
    if (g_locker.invSel >= total) { // Random: the roll, clamped
        int32_t r = g_locker.invRoll;
        if (r < 0 || r >= total) r = 0;
        return r;
    }
    return g_locker.invSel;
}
void LockerRollRandom() {
    const int32_t total = LockerInvTotal();
    g_locker.invRoll =
        total > 1 ? MISC::GET_RANDOM_INT_IN_RANGE(0, total - 1) : 0;
}

// ----- locker menu hooks (family 4, page 0) -----------------------------------
// Off-duty rows (StarkillerVv, 2026-10-19): Outfit / Last
// Duty Outfit / the six uniform sliders — Head, Arms,
// Accessories, Gear, Insignia, Props — / Inventory /
// Confirm. The Agency and Character rows are gone and Top
// is no longer a row: the agency is standing state (the
// duty path resolves it as before), the uniform pick drives
// the model on its own, and the Top (JBIB) variation still
// applies on every dress — at its default, through the
// dress rule (ApplyCharLook), exactly as the original duty
// path applied it without a creator visit. The Outfit row
// is the original LSPDNX uniform picker (uniform_tables.h):
// Default leaves the Inventory pick's loadout ped in
// charge; a uniform makes its model the preview/duty
// model, exactly as the original's uniform WAS the model.
// Last Duty Outfit is an action row: a press wears the
// stored previous shift's look (LXP13) — uniform, sliders
// and touched state — and the sliders reflect it; with no
// stored look the row's value stays empty and a press does
// nothing. The sliders are the original character creator's
// rows (LSPDNX_CHAR_NUDGE semantics): Left/Right wraps the
// value within the posed ped's LIVE drawable count for the
// slot, the -1 "None" position included on the four slots
// that have one; every adjust marks the preview dirty —
// the posed ped re-dresses on the next LockerPreviewSync,
// live. Changing the Outfit resets the sliders to the
// original's defaults (the creator's agency row reset them
// the same way — its model changed underneath them). The
// selection itself is session state: the original persisted
// nothing; the WORN look is what LXP13 records.
int32_t LockerMenuRowCount() {
    if (g_core.onDuty) return 2;
    return 10;
}
void LockerMenuRow(int32_t row, const char*& label, StrBuf& value) {
    if (g_core.onDuty) {
        if (row == 0) {
            label = "Status";
            value.Add("On duty - ");
            value.Add(kAgencyShort[g_core.agency]);
            return;
        }
        label = "Duty";
        value.Add("Go Off Duty");
        return;
    }
    if (row == 0) {
        label = "Outfit";
        value.Add(g_charLook.uniform >= 0
                      ? kUniforms[g_charLook.uniform].name
                      : "Default");
        return;
    }
    if (row == 1) {
        label = "Last Duty Outfit";
        if (g_lastDutyStore && g_lastDutyStore->present)
            value.Add(g_lastDutyStore->uniform >= 0
                          ? kUniforms[g_lastDutyStore->uniform].name
                          : "Default");
        return; // no stored look: the value stays empty —
                // the honest empty state (nothing worn yet)
    }
    if (row >= 2 && row <= 7) {
        const int32_t s = row - 1; // slots 1..6 (Head..Props);
                                   // slot 0 (Top) has no row
        label = kCharSlots[s].label;
        const int32_t v = g_charLook.v[s];
        if (v < 0) value.Add("None");
        else value.Num(v);
        return;
    }
    if (row == 8) {
        label = "Inventory";
        const int32_t total = LockerInvTotal();
        if (g_locker.invSel >= total) {
            value.Add("Random");
            return;
        }
        int32_t ag = 0, li = 0;
        if (LockerInvAt(g_locker.invSel, ag, li)) {
            value.Add(kAgencyShort[ag]);
            value.Add(" - ");
            value.Add(kAgencyLoadouts[ag].items[li].name);
        }
        return;
    }
    label = "Confirm"; // a button row (LSPDFR's shape):
    return;            // no value column
}
const char* LockerMenuRowDesc(int32_t row) {
    if (g_core.onDuty) {
        if (row == 0) return "On duty - end your shift at a locker room";
        return "End your shift and restore your civilian "
               "character.";
    }
    // LSPDFR's own row descriptions (decomp PoliceStationManager)
    // where it has them; the Outfit row's per-uniform lines are
    // the original LSPDNX menu's own descriptions, and the
    // slider lines are authored in the same plain voice (the
    // original creator panel carried no descriptions).
    if (row == 0)
        return g_charLook.uniform >= 0
                   ? kUniforms[g_charLook.uniform].desc
                   : "Your character's own uniform.";
    if (row == 1) {
        if (g_lastDutyStore && g_lastDutyStore->present)
            return "The outfit you wore on your last shift - "
                   "A wears it now.";
        return "No outfit stored yet - the look you wear is "
               "saved when a shift starts.";
    }
    if (row >= 2 && row <= 7) {
        switch (row) {
            case 2: return "Select your head variation.";
            case 3: return "Select your arms variation.";
            case 4: return "Select your accessories.";
            case 5: return "Select your gear.";
            case 6: return "Select your insignia.";
            default: return "Select your head prop.";
        }
    }
    if (row == 8) return "Select an inventory to equip.";
    return "Save your selection.";
}
void LockerMenuAdjustRow(int32_t row, int32_t dir) {
    if (g_core.onDuty || dir == 0) return;
    if (row == 0) {
        // Outfit: positions 0 = Default, 1..9 = the uniforms.
        // A change resets the sliders to the original's
        // defaults (the creator's agency rule) and counts as
        // touching the selection.
        const int32_t total = kUniformCount + 1;
        const int32_t pos = g_charLook.uniform + 1;
        const int32_t next = (pos + dir + total) % total;
        if (next - 1 != g_charLook.uniform) {
            g_charLook.uniform = next - 1;
            for (int32_t s = 0; s < kCharSlotCount; ++s)
                g_charLook.v[s] = kCharDefaults[s];
            g_charLook.touched = true;
            g_locker.previewDirty = true;
        }
        return;
    }
    if (row == 1) {
        // Last Duty Outfit: an action row, not a slider — any
        // adjust press (Left / Right / A all land here through
        // the menu dispatch) wears the stored look: uniform,
        // every slider value and the touched state, applied
        // to the selection at once so the preview re-dresses
        // and the slider rows reflect the stored values. No
        // stored look: the press does nothing.
        if (!g_lastDutyStore || !g_lastDutyStore->present) return;
        g_charLook.uniform = g_lastDutyStore->uniform;
        for (int32_t s = 0; s < kCharSlotCount; ++s)
            g_charLook.v[s] = g_lastDutyStore->v[s];
        g_charLook.touched = g_lastDutyStore->touched;
        g_locker.previewDirty = true;
        return;
    }
    if (row >= 2 && row <= 7) {
        // A creator slider (LSPDNX_CHAR_NUDGE, bidirectional):
        // wrap within the posed ped's live count for the slot —
        // below the range wraps to the top, at/above the count
        // wraps to the bottom (-1 = None where the slot has
        // one, else 0). Rows map to slots 1..6: slot 0 (Top)
        // has no row anymore — the dress rule applies it at
        // its default on every dress.
        const int32_t s = row - 1;
        const CharSlotDef& sd = kCharSlots[s];
        const Ped ped = PLAYER::PLAYER_PED_ID();
        int32_t cap = ped ? CharSlotLiveCount(ped, s) : 1;
        if (cap < 1) cap = 1;
        const int32_t lo = sd.allowNone ? -1 : 0;
        int32_t v = g_charLook.v[s] + dir;
        if (v < lo) v = cap - 1;
        if (v >= cap) v = lo;
        g_charLook.v[s] = v;
        g_charLook.touched = true;
        g_locker.previewDirty = true;
        return;
    }
    if (row == 8) {
        // Positions: 0..total-1 = EVERY agency's loadouts
        // (flattened, agency order), total = Random (rolling
        // INTO Random rolls it, once).
        const int32_t total = LockerInvTotal();
        const int32_t positions = total + 1;
        const int32_t was = g_locker.invSel;
        g_locker.invSel = (g_locker.invSel + dir + positions) % positions;
        if (g_locker.invSel >= total && was < total) LockerRollRandom();
        g_locker.previewDirty = true;
        return;
    }
}

// ----- locker scene lifecycle ---------------------------------------------------
void LockerCamDown() {
    if (!g_locker.cam) return;
    if (g_dutyNat.renderCams)
        CAMERA::RENDER_SCRIPT_CAMS(false, false, 0, true, false, 0);
    if (g_dutyNat.setCamActive)
        CAMERA::SET_CAM_ACTIVE(g_locker.cam, false);
    if (g_dutyNat.destroyCam) CAMERA::DESTROY_CAM(g_locker.cam, false);
    g_locker.cam = 0;
}
float LockerWrapDeg(float h) {
    while (h >= 360.0f) h -= 360.0f;
    while (h < 0.0f) h += 360.0f;
    return h;
}
// Freestanding atan2 (the link has no libm): the standard
// ratio-polynomial approximation, error well under a degree —
// ample for a heading. Returns radians.
float LockerAtan2(float y, float x) {
    const float ay = y < 0.0f ? -y : y;
    const float ax = x < 0.0f ? -x : x;
    const float mn = ax < ay ? ax : ay;
    const float mx = ax > ay ? ax : ay;
    if (mx < 1e-6f) return 0.0f;
    const float a = mn / mx;
    const float s = a * a;
    float r = -0.013480693f;
    r = r * s + 0.057477314f;
    r = r * s - 0.121239071f;
    r = r * s + 0.195635925f;
    r = r * s - 0.332994597f;
    r = r * s + 0.999995630f;
    const float small = r * a; // atan(a), a in [0,1]
    const float kPi = 3.14159265f;
    float ang = (ay > ax) ? (kPi * 0.5f - small) : small;
    if (x < 0.0f) ang = kPi - ang;
    if (y < 0.0f) ang = -ang;
    return ang;
}
// The locker camera, set ONCE at open — LSPDFR 0.4.9's own
// transform, extracted from the decomp (docs/LOCKER-CAMERA-
// FINDINGS.md §2 + §6): FOV 40; position = the posed ped's
// offset (-0.5, 3.0, 0.2) in his heading frame; a FIXED
// rotation (pitch -5, roll 0, yaw = pose heading + 200) — no
// aim call; one HAND_SHAKE at 0.1. No per-frame re-assertion:
// a model swap re-poses the same ped at the same point and
// heading, so the static frame stays valid all scene long.
// Every Vector3 here is MakeVec-built or game-built — the
// shipped rig's brace aggregates delivered (x, z, 0) through
// the SDK's padded Vector3 and put this camera at sea level
// (the defect class of AUDIT-FLAW-REGISTER G-10).
void LockerCamSetup(Ped ped) {
    if (!g_locker.cam) return;
    if (g_dutyNat.setCamFov) CAMERA::SET_CAM_FOV(g_locker.cam, 40.0f);
    Vector3 cp;
    if (g_dutyNat.getOffset) {
        cp = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
            ped, MakeVec(-0.5f, 3.0f, 0.2f));
    } else {
        // Fallback: the same composition by hand in the ped's
        // heading frame (forward (sin, cos), right (cos, -sin)).
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
        const float rad = g_locker.poseHeading * 0.017453292f;
        const float sn = DoorSin(rad), cs = DoorCos(rad);
        cp = MakeVec(pp.x + cs * -0.5f + sn * 3.0f,
                     pp.y - sn * -0.5f + cs * 3.0f, pp.z + 0.2f);
    }
    g_locker.camX = cp.x;
    g_locker.camY = cp.y;
    g_locker.camZ = cp.z;
    if (g_dutyNat.setCamCoord) CAMERA::SET_CAM_COORD(g_locker.cam, cp);
    if (g_dutyNat.setCamRot)
        CAMERA::SET_CAM_ROT(
            g_locker.cam,
            MakeVec(-5.0f, 0.0f,
                    LockerWrapDeg(g_locker.poseHeading + 200.0f)),
            2);
    if (g_dutyNat.shakeCam)
        CAMERA::SHAKE_CAM(g_locker.cam, "HAND_SHAKE", 0.1f);
}
// Face Camera (R3, LSPDFR's own locker key): LSPDFR never
// moves the camera — the PED turns to face it (findings §3).
// Heading = the direction from the ped to the camera position
// (GTA heading convention: 0 = north, clockwise — atan2(dx,
// dy)), applied instantly; the ped is frozen in place, so a
// task-driven turn could not run anyway.
void LockerFaceCamera(Ped ped) {
    if (!g_locker.cam) return;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
    const float dx = g_locker.camX - pp.x;
    const float dy = g_locker.camY - pp.y;
    if (dx * dx + dy * dy < 0.01f) return;
    if (g_dutyNat.setHeading)
        ENTITY::SET_ENTITY_HEADING(
            ped, LockerWrapDeg(LockerAtan2(dx, dy) * 57.2957795f));
}
// The default police guy (2026-11-15, StarkillerVv's order):
// opening the locker shows the default cop, never the story
// character, never freemode. Default agency LSPD, male —
// resolved through the tree's own creator map, not a literal
// hash: kCharMap[0][0] is the LSPD male uniform index.
// S_M_Y_COP_01 (0x5E3DA4A4 — the self-test pins it at
// kWantModels[0]).
uint32_t LockerDefaultCopModel() {
    return kUniforms[kCharMap[0][0]].model;
}
// The PREVIEW model (LockerPreviewSync / the landing block):
// the selected uniform's model, or the default cop for
// Default. The duty model differs on Default: Confirm sets
// presetModel to the uniform's model, or 0 — and 0 means the
// Inventory pick's loadout ped (a picked uniform IS the
// model, the original's semantics). A loadout ped is never
// a preview model, though — the loadout tables carry
// freemode peds by construction, and staging one would put
// freemode back in the locker (2026-11-15). Uniform models
// are cop NPC models, so they are safe to stage.
uint32_t LockerPreviewModel() {
    if (g_charLook.uniform >= 0)
        return kUniforms[g_charLook.uniform].model;
    return LockerDefaultCopModel();
}
void LockerPreviewSync(Ped ped) {
    const uint32_t want = LockerPreviewModel();
    if (want == g_locker.shownModel) {
        // Same model, new selection (a slider nudge, an
        // inventory hop, or the Default return): re-dress to
        // the model's default variation so the look is the
        // selection's, not a leftover, then layer the uniform
        // look back on top (the restored selection previews
        // live, like every other row).
        PED::SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
        ApplyCharLook(ped);
        g_locker.previewDirty = false;
        return;
    }
    // A uniform IS a model — kUniforms carries no component
    // data, the model is the outfit — so the selected outfit
    // can only show by swapping the preview ped to it. Stage
    // the swap through the shipped landing block in
    // LockerSceneTick: the same machinery the open uses for
    // the default cop (REQUEST_MODEL + 5 s deadline; the
    // landing re-dresses, re-poses and freezes). Only
    // uniform models are ever staged here (cop NPC models);
    // a loadout ped is never a preview model (freemode by
    // construction). The direct call from LockerOpen lands
    // here with a stage already in flight (the default cop),
    // so it never re-stages the open. (2026-11-15: the
    // 900563dd preview dressed the standing cop and never
    // swapped on a uniform cycle, so the menu text changed
    // and the ped never did — the reported defect.)
    if (g_locker.stageModel == 0) {
        g_locker.stageModel = want;
        g_locker.stageDeadline = MISC::GET_GAME_TIMER() + 5000;
        STREAMING::REQUEST_MODEL(want);
    }
    g_locker.previewDirty = false;
}
bool LockerOpen(int32_t station) {
    ProbeDutyNatives();
    g_locker.station = station;
    // LSPDFR's pose rule (findings §6): the character stands
    // on the duty point at (duty heading + 180) % 360.
    g_locker.poseHeading =
        LockerWrapDeg(kDutyPoints[station].heading + 180.0f);
    // Inventory starts on the standing pick: the persisted
    // loadout index within its owning agency (the session
    // loadoutAgency when a pick is in flight, else the
    // standing agency), expressed as a flat position in the
    // all-agencies list; Random exists only when dialled in.
    {
        const int32_t ag = g_core.loadoutAgency >= 0
                               ? g_core.loadoutAgency
                               : LockerAgency();
        int32_t li = g_core.loadoutIdx;
        const int32_t n = kAgencyLoadouts[ag & 15].count;
        if (li < 0 || li >= n) li = 0;
        g_locker.invSel = LockerInvFlat(ag, li);
        g_locker.invRoll = g_locker.invSel;
    }
    if (g_core.onDuty) return true; // the status readout only
    if (g_core.dutyStage != 0) return false; // a duty transition
        // is mid-flight (boot recovery): no scene on top of it
    Ped ped = 0;
    if (!PlayerReady(ped)) return true; // menu without the scene
    // The preview dresses the PLAYER ped, so the civilian is
    // captured + saved FIRST — duty-on's own contract (a failed
    // save means no scene and no menu).
    CaptureSnapshot(ped, g_civ);
    // Face pairing (EUP Stage 2), same contract as BeginDutyOn:
    // the held locker snapshot carries its face too, so a held
    // snapshot restores (LockerFinishRestore) and a Confirm
    // shift's off-duty restore both find the paired record.
    const bool facePresent = CaptureFace(ped, g_civ);
    if (!SaveCapturedFace(facePresent)) {
        g_civ.valid = false;
        Notify("LSPDNX: Civilian snapshot failed to save - locker "
               "unavailable");
        return false;
    }
    if (!g_civStore || !g_civStore->Save(g_civ)) {
        g_civ.valid = false;
        Notify("LSPDNX: Civilian snapshot failed to save - locker "
               "unavailable");
        return false;
    }
    g_core.snapshotState = 1;
    g_core.lockerSnapHeld = true;
    // Pose him at the point on the LSPDFR pose heading, frozen.
    const DutyPointDef& p = kDutyPoints[station];
    if (g_dutyNat.setCoords)
        ENTITY::SET_ENTITY_COORDS(ped, MakeVec(p.x, p.y, p.z), false,
                                  false, false, false);
    if (g_dutyNat.setHeading)
        ENTITY::SET_ENTITY_HEADING(ped, g_locker.poseHeading);
    if (g_dutyNat.freezePos) ENTITY::FREEZE_ENTITY_POSITION(ped, true);
    g_locker.active = true;
    g_locker.shownModel = g_civ.model;
    // Open on the default cop (2026-11-15, StarkillerVv's
    // order): the preview ped is the default police guy.
    // The swap lands async through the shipped landing block
    // in LockerSceneTick; the snapshot stays held, so B-out
    // still restores the civilian exactly. Only the cop model
    // is ever staged here — never a loadout ped (freemode by
    // construction). Uniform cycles stage their own models
    // through LockerPreviewSync (2026-11-15, the outfit-cycle
    // fix); the open always stages the default cop.
    g_locker.stageModel = LockerDefaultCopModel();
    g_locker.stageDeadline = MISC::GET_GAME_TIMER() + 5000;
    STREAMING::REQUEST_MODEL(g_locker.stageModel);
    g_locker.restoreStage = 0;
    g_locker.lostAt = 0;
    g_locker.openLanded = false;
    g_locker.previewDirty = true;
    // The scripted camera: the locker's OWN rig, anchored on
    // the posed ped at the duty point (LockerCamSetup — set
    // once, LSPDFR's transform). Without its probes the menu
    // still opens — the preview then plays out in the game's
    // own camera.
    g_locker.cam = 0;
    if (g_dutyNat.createCam && g_dutyNat.setCamActive &&
        g_dutyNat.renderCams) {
        g_locker.cam =
            CAMERA::CREATE_CAM("DEFAULT_SCRIPTED_CAMERA", false);
        if (g_locker.cam) {
            CAMERA::SET_CAM_ACTIVE(g_locker.cam, true);
            CAMERA::RENDER_SCRIPT_CAMS(true, false, 0, true, false, 0);
            LockerCamSetup(ped);
        }
    }
    LockerPreviewSync(ped);
    return true;
}
// Confirm's exit: the scene comes down and the snapshot stays
// HELD — duty-on consumes it (BeginDutyOn skips its capture).
void LockerSceneEnd() {
    Ped ped = 0;
    if (PlayerReady(ped) && g_dutyNat.freezePos)
        ENTITY::FREEZE_ENTITY_POSITION(ped, false);
    LockerCamDown();
    g_locker.active = false;
    g_locker.stageModel = 0;
    g_locker.restoreStage = 0;
}
void LockerConfirm() {
    if (g_core.onDuty) return;
    // Save the selection: the inventory pick — the ROLL when
    // Random was dialled (the preview he saw is the shift he
    // gets) — decomposed to its owning agency + index for the
    // duty path's loadout resolution, and the uniform pick as
    // the duty model (presetModel, BeginDutyOn's precedence:
    // it outranks the loadout's own ped). The agency follows
    // the outfit taken (StarkillerVv, 2026-11-01): Confirm is
    // the locker's one commit point — every selection effect
    // lands here, never on an adjust (the Outfit cycle, the
    // slider nudges and the Last Duty Outfit wear only stage
    // g_charLook, exactly as they always have; an aborted
    // locker visit therefore moves no agency). A uniform
    // outfit commits its map agency; a Default outfit is the
    // inventory pick's own ped, so the pick's agency commits.
    int32_t ag = LockerAgency(), li = 0;
    const bool invOk = LockerInvAt(LockerInventoryIdx(), ag, li);
    if (!invOk) {
        ag = LockerAgency();
        li = 0;
    }
    g_core.loadoutAgency = ag;
    g_core.loadoutIdx = li;
    g_core.presetModel = g_charLook.uniform >= 0
                             ? kUniforms[g_charLook.uniform].model
                             : 0;
    g_core.presetIdx = -1;
    const int32_t outfitAgency =
        g_charLook.uniform >= 0
            ? UniformAgency(g_charLook.uniform)
            : invOk ? ag : -1;
    if (outfitAgency >= 0) OutfitAgencySelect(outfitAgency);
    g_core.dirty = true;
    LockerSceneEnd();
    g_menu.open = false;
    // The shift starts through the shipped path (SET_DUTY queues
    // it; ApplyPendingDuty runs BeginDutyOn at the point, which
    // skips its capture — the locker holds the snapshot).
    ScriptHook::invoke<void>(LxApi::SET_DUTY, 1);
}
// The abort exit (B / LB+Up / the lapse rule): restore the
// civilian from the held snapshot and invalidate it, exactly as
// a duty restore consumes it — minus the duty events (he never
// went on duty). The model reload stages first.
void LockerAbort() {
    LockerCamDown();
    g_locker.active = false;
    g_locker.stageModel = 0;
    STREAMING::REQUEST_MODEL(g_civ.model);
    g_locker.restoreStage = 1;
    g_locker.stageDeadline = MISC::GET_GAME_TIMER() + 5000;
}
void LockerFinishRestore() {
    Ped ped = 0;
    if (!PlayerReady(ped)) { g_locker.restoreStage = 0; return; }
    PLAYER::SET_PLAYER_MODEL(PLAYER::PLAYER_ID(), g_civ.model);
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_civ.model);
    ped = PLAYER::PLAYER_PED_ID(); // re-fetch after the model swap
    WEAPON::REMOVE_ALL_PED_WEAPONS(ped, false);
    for (int i = 0; i < g_civ.weaponCount; ++i)
        WEAPON::GIVE_WEAPON_TO_PED(ped, g_civ.weaponHash[i],
                                   g_civ.weaponAmmo[i], false, false);
    for (int c = 0; c < kSnapComps; ++c)
        PED::SET_PED_COMPONENT_VARIATION(ped, c, g_civ.comp[c][0],
                                         g_civ.comp[c][1],
                                         g_civ.comp[c][2]);
    for (int a = 0; a < kSnapProps; ++a) {
        if (g_civ.prop[a][0] >= 0)
            PED::SET_PED_PROP_INDEX(ped, a, g_civ.prop[a][0],
                                    g_civ.prop[a][1], false);
        else
            PED::CLEAR_PED_PROP(ped, a);
    }
    // The paired face goes back with the civilian (EUP
    // Stage 2), as in FinishRestore.
    RestoreFaceApply(ped);
    // Max before health, as in FinishRestore (AUDIT-G F-G1);
    // same > 0 guard on the parsed snapshot field.
    if (g_civ.maxHealth > 0)
        ENTITY::SET_ENTITY_MAX_HEALTH(ped, g_civ.maxHealth);
    ENTITY::SET_ENTITY_HEALTH(ped, g_civ.health, 0);
    PED::SET_PED_ARMOUR(ped, g_civ.armour);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, int32_t(kRelGroupPlayer));
    if (g_dutyNat.freezePos) ENTITY::FREEZE_ENTITY_POSITION(ped, false);
    g_civ.valid = false;
    if (g_civStore) g_civStore->Invalidate();
    if (g_faceStore) g_faceStore->Invalidate();
    g_core.snapshotState = 2;
    g_core.lockerSnapHeld = false;
    // The other restore exit clears the inventory pick too
    // (AUDIT-G F-G7, as in FinishRestore): a snapshot-consuming
    // restore never leaves a cross-agency loadoutAgency standing
    // for a later non-locker duty-on to resolve against.
    g_core.loadoutAgency = -1;
    g_locker.restoreStage = 0;
}
void LockerSceneTick() {
    ProbeDutyNatives();
    // The abort restore runs with the menu closed.
    if (g_locker.restoreStage == 1) {
        Ped ped = 0;
        if (!PlayerReady(ped)) return;
        if (STREAMING::HAS_MODEL_LOADED(g_civ.model)) {
            LockerFinishRestore();
        } else if (MISC::GET_GAME_TIMER() > g_locker.stageDeadline) {
            // DutyStageTick's timeout shape: keep the snapshot
            // (a later boot recovery can still restore it),
            // unstage the player, drop the hold.
            if (g_dutyNat.freezePos)
                ENTITY::FREEZE_ENTITY_POSITION(ped, false);
            g_core.lockerSnapHeld = false;
            g_locker.restoreStage = 0;
            Notify("LSPDNX: Locker restore timed out - snapshot kept");
        }
        return;
    }
    if (!g_locker.active) return;
    // Every menu exit that is not Confirm lands here (B, LB+Up,
    // the lapse rule) on the tick after the menu closed.
    if (!g_menu.open) { LockerAbort(); return; }
    Ped ped = 0;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (!PlayerReady(ped)) {
        if (g_locker.lostAt == 0) g_locker.lostAt = now + 2000;
        if (now > g_locker.lostAt) {
            // Ped lost (death / cutscene): the scene comes down
            // WITHOUT touching the snapshot — the boot-style
            // recovery owns the civilian from here.
            LockerCamDown();
            g_locker.active = false;
            g_locker.stageModel = 0;
            g_core.lockerSnapHeld = false;
        }
        return;
    }
    g_locker.lostAt = 0;
    // Face Camera: R3 (INPUT_LOOK_BEHIND), LSPDFR's own locker
    // key (GameControl.LookBehind in the decomp) — turns the
    // PED to face the (static) camera; the camera never moves.
    if (CtrlJust(kCtrlLookBehind)) LockerFaceCamera(ped);
    // Preview staging (SET_PLAYER_MODEL is async — the duty
    // machine's shape): a model change lands when it loads.
    // The open stages the default cop (LockerDefaultCopModel)
    // and it lands here; a uniform cycle stages its uniform's
    // model through LockerPreviewSync and lands the same way.
    // Nothing here ever stages a loadout ped (freemode by
    // construction).
    if (g_locker.stageModel != 0) {
        if (STREAMING::HAS_MODEL_LOADED(g_locker.stageModel)) {
            const uint32_t m = g_locker.stageModel;
            PLAYER::SET_PLAYER_MODEL(PLAYER::PLAYER_ID(), m);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(m);
            ped = PLAYER::PLAYER_PED_ID(); // re-fetch
            PED::SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
            ApplyCharLook(ped);
            if (g_dutyNat.setHeading)
                ENTITY::SET_ENTITY_HEADING(ped, g_locker.poseHeading);
            if (g_dutyNat.freezePos)
                ENTITY::FREEZE_ENTITY_POSITION(ped, true);
            g_locker.shownModel = m;
            g_locker.stageModel = 0;
            // A selection that moved while this model was
            // loading re-syncs on the next tick, so the
            // preview follows the selection instead of showing
            // a stale uniform. The OPEN landing settles
            // unconditionally: opening the locker previews the
            // default cop (2026-11-15 order), whatever the
            // stored selection says.
            g_locker.previewDirty =
                g_locker.openLanded && (LockerPreviewModel() != m);
            g_locker.openLanded = true;
        } else if (now > g_locker.stageDeadline) {
            g_locker.stageModel = 0; // keep the current preview
            g_locker.previewDirty = false;
        }
    } else if (g_locker.previewDirty) {
        LockerPreviewSync(ped);
    }
}

void DutyFlowTick() {
    ProbeDutyNatives();
    if (g_menu.open || CompShellOpen() || StopActive()) return;
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    // Marker: the nearest duty point on the player's floor within
    // draw reach — the LSPDFR-style vertical cylinder, in the
    // house translucent style (the pullover pillar's proportions,
    // station blue, no bob/face/rotate choreography).
    if (g_dutyNat.drawMarker) {
        const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
        int32_t best = -1;
        float bestD = 3.4e38f;
        for (int32_t i = 0; i < 11; ++i) {
            const DutyPointDef& p = kDutyPoints[i];
            const float dz = pos.z - p.z;
            if (dz > kDutyPointFloor || dz < -kDutyPointFloor) continue;
            const float dx = pos.x - p.x, dy = pos.y - p.y;
            const float d = dx * dx + dy * dy;
            if (d < bestD) { bestD = d; best = i; }
        }
        if (best >= 0 && bestD < 60.0f * 60.0f) {
            const DutyPointDef& p = kDutyPoints[best];
            // The marker stands ON the duty point: drawn a
            // half-height BELOW the point's z, because the
            // cylinder renders a half-height above its drawn
            // z (kDutyMarkerScaleZ note) — the base lands
            // exactly on the point's z at every station
            // (MRPD's locker-room floor, 30.69).
            GRAPHICS::DRAW_MARKER(
                kDutyMarkerType,
                MakeVec(p.x, p.y, p.z - kDutyMarkerScaleZ * 0.5f),
                MakeVec(0.0f, 0.0f, 0.0f), MakeVec(0.0f, 0.0f, 0.0f),
                MakeVec(1.8f, 1.8f, kDutyMarkerScaleZ), 0, 120, 255,
                100, false, false, kDutyMarkerRotOrder, false,
                nullptr, nullptr, false);
        }
    }
    int32_t st = 0;
    if (!DutyPointContext(ped, true, kDutyPointRange, st)) return;
    DutyPromptLine("~INPUT_FRONTEND_RIGHT~ Duty");
    if (StopPadJust(kCtrlRight)) {
        g_dutyFlow.station = st;
        // The Police Locker stages its scene at open (off duty);
        // a refused open (the civilian snapshot could not be
        // saved) opens nothing — the locker never dresses a
        // character it cannot restore.
        if (!LockerOpen(st)) return;
        g_menu.open = true;
        g_menu.page = 0;
        g_menu.row = 0;
        MenuCaptureInput();
    }
}

// ----- vehicle selection scene ------------------------------------------------------
// The Vehicle Selector (corrected 2026-10-19, docs/DUTY-FLOW-PREP.md
// stage 2): at a garage-capable station, ON DUTY (the scene is a
// duty facility — off duty there is no prompt at all), on foot, the
// prompt offers the scene and D-pad Right opens it. The preview car
// stands IN THE STATION'S GARAGE at its GarageSpawnPosition (for
// MRPD that point is inside the underground parking garage) and
// the player views it with the game's own camera (the scripted
// sweep rig was deleted 2026-10-19 — see SceneOpen). The roster
// is the FULL list for every cop (StarkillerVv, 2026-10-19):
// kSceneRoster, every agency's cars, `police` first — the agency
// restriction is gone. The panel is his screenshot's structure
// skinned in the house chrome under a hero "Patrol Vehicle"
// title: Vehicle / Siren / one row per existing Extra / Color /
// Select & Continue (last); the vehicle's display name + the
// agency's department line ride a bottom-right overlay. Select &
// Continue delivers the car IN THE BAY — it spawns where the
// preview stands, level-4 spawn spec applied, washed clean,
// and wearing the dialled colour (or its own factory colours
// on the Color row's Default stop),
// player seated (the parking-lot warp-out was removed the same
// day; kStationWarps retired with it). Input follows the Mark
// Position capture discipline: the scene captures the controls
// every tick, and Select/Cancel only arm after the opening press
// (and every press) releases — the press that opened the scene
// can never confirm it.
SceneState g_scene;

const AgencyVehiclesDef& SceneList() {
    // The FULL roster for every cop (StarkillerVv, 2026-10-19):
    // the agency restriction is gone — kSceneRoster is the
    // generated union of every agency's vehicles, `police`
    // first. (The locker and the loadout still key off the
    // agency; only this list is de-restricted.)
    return kSceneRoster;
}
bool SceneWantedPreview(uint32_t& modelOut, int32_t& stationOut) {
    if (!g_scene.active) return false;
    const AgencyVehiclesDef& list = SceneList();
    if (list.count <= 0) return false;
    int32_t i = g_scene.idx;
    if (i < 0 || i >= list.count) i = 0;
    modelOut = list.items[i].model;
    stationOut = g_scene.station;
    return true;
}
bool GaragePromptHolds() {
    if (g_scene.active) return true;
    if (!g_core.onDuty || g_menu.open) return false;
    Ped ped = 0;
    if (!PlayerReady(ped)) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    if (kSceneRoster.count <= 0) return false;
    int32_t st = -1;
    return GarageZoneStation(st);
}
// (The LSPDFR CamStart -> CamEnd -> CamPoint sweep rig that
// composed its frames through a helper here was DELETED on
// StarkillerVv's direction, 2026-10-19: on hardware the garage
// interior never appeared under it — its camera calls were
// also three of the tree's five padded-Vector3 brace-inits
// (G-10), so the delivered camera sat at sea level in a tree
// canopy. The selector is back to the BASIC Phase 2
// presentation: the preview car stands at the station's
// garage bay and the player views it with the game's own
// camera, standing in the garage — no scripted camera at all.
// docs/DUTY-FLOW-PREP.md Stage 2 carries the reversal.)
void SceneOpen(int32_t station) {
    g_scene.active = true;
    g_scene.station = station;
    g_scene.focus = 0;
    g_scene.sirenStage = kDlsStageDefault;
    g_scene.sirenPreview = 0;
    g_scene.sirenEngaged = -1;
    g_scene.extraTouched = 0;
    g_scene.extraOn = 0;
    g_scene.lastPreview = 0;
    g_scene.wantClaim = 0;
    g_scene.armConfirm = false;
    g_scene.armCancel = false;
    g_scene.lostAt = 0;
    // The roster always opens on its first entry — `police`,
    // the Police Cruiser (StarkillerVv, 2026-10-19: the list
    // starts with police and so does the selection; the old
    // preselect-the-current-car behaviour went with the agency
    // restriction). The Color row resets to Default with it.
    g_scene.idx = 0;
    g_scene.colorIdx = 0;
    g_scene.colorPreview = 0;
    g_scene.colorApplied = -1;
    g_scene.factoryPreview = 0;
    g_scene.factoryKnown = false;
    g_scene.latchExtras = -1;
    g_scene.latchHold = false;
    // No camera work at all (the sweep rig is deleted — see the
    // note above): GaragePreviewTick stages the highlighted car
    // at the station's garage bay and the player views it with
    // the game's own camera from where he stands in the garage.
    MenuCaptureInput();
}
// Existing extras on the live preview (ids 1..12, the catalog
// the shipped scene always used) — the panel carries one row per
// existing extra, LSPDFR's own accounting (his screenshot's car
// had two: Extra 1 / Extra 2).
int32_t SceneExtraCount() {
    const Vehicle preview = g_garage.preview;
    if (!preview || !ENTITY::DOES_ENTITY_EXIST(preview) ||
        !g_p2n.extraExists)
        return 0;
    int32_t n = 0;
    for (int32_t id = 1; id <= 12; ++id)
        if (VEHICLE::DOES_EXTRA_EXIST(preview, id)) ++n;
    return n;
}
// Index of the extra id behind panel row r (rows 2.. are extras in
// id order), or 0 when the row isn't an extra row.
int32_t SceneExtraIdAtRow(int32_t r) {
    const Vehicle preview = g_garage.preview;
    if (!preview || !ENTITY::DOES_ENTITY_EXIST(preview) ||
        !g_p2n.extraExists)
        return 0;
    int32_t seen = -1;
    for (int32_t id = 1; id <= 12; ++id) {
        if (!VEHICLE::DOES_EXTRA_EXIST(preview, id)) continue;
        ++seen;
        if (2 + seen == r) return id;
    }
    return 0;
}
// ----- panel height latch ---------------------------------------
// The deferred swap keeps the panel WHOLE during a load, but
// the swap itself lands in one tick: the new car's extra rows
// replaced the old car's between two draws, so when the two
// cars' extra counts differed the panel's bottom edge stepped
// to the new height on the completion frame (the flicker
// audit's one surviving mechanism, 2026-10-19). The latch
// holds the DRAWN extra count at the standing preview's count
// from the moment a load arms (GaragePreviewTick) through the
// completion tick's draw; SceneLatchTick releases it on the
// following tick, and the row set then reflects the new car
// inside a panel whose height never moved during the switch.
// The latch is layout state only: SceneExtraIdAtRow (the
// toggle's authority) always reads the LIVE preview, so a row
// the latch draws past the new car's real extras has no extra
// id, renders as an inert blank in SceneDrawPanel, and can
// never be toggled. A failed load ends the latch with it: the
// preview tick releases the latch on the timeout / create-null
// exits, so the panel honestly shrinks to its 4 base rows on
// that very draw, exactly as before the latch existed.
void SceneLatchRelease() {
    g_scene.latchExtras = -1;
    g_scene.latchHold = false;
}
void SceneLatchArm() {
    // The standing preview's count — never a stale one: a
    // mid-load re-highlight re-arms against the same standing
    // preview after abandoning the in-flight load.
    g_scene.latchExtras = SceneExtraCount();
    g_scene.latchHold = false;
}
void SceneLatchComplete() {
    if (g_scene.latchExtras >= 0) g_scene.latchHold = true;
}
void SceneLatchTick() {
    if (g_scene.latchHold) SceneLatchRelease();
}
// The extra count the panel's layout uses: the latched count
// while a switch is in flight (or on its completion draw),
// the live count otherwise.
int32_t SceneDrawnExtraCount() {
    return g_scene.latchExtras >= 0 ? g_scene.latchExtras
                                    : SceneExtraCount();
}
int32_t SceneRowCount() { return 4 + SceneDrawnExtraCount(); }
// The Color row's index: right after the Extra rows, before
// Select & Continue (always the last row).
int32_t SceneColorRow() { return 2 + SceneDrawnExtraCount(); }
// Drop the siren audition: native off on the preview it was
// engaged on (if it still exists) and the backend desire released
// — the reconciler restores the written block, and the instance's
// own sync resumes ownership on the next DlsTick.
void SceneSirenReset() {
    if (g_scene.sirenEngaged >= 0 && g_scene.sirenPreview &&
        ENTITY::DOES_ENTITY_EXIST(g_scene.sirenPreview) &&
        g_p2n.setSiren)
        VEHICLE::SET_VEHICLE_SIREN(g_scene.sirenPreview, false);
    g_scene.sirenEngaged = -1;
    g_scene.sirenPreview = 0;
    if (g_sceneSirenOwnsSync) {
        DlsMemSync(false, nullptr, kDlsStageOff, 0, 0);
        g_sceneSirenOwnsSync = false;
    }
}
void SceneClose() {
    SceneSirenReset();
    g_scene.active = false;
    g_scene.wantClaim = 0;
    g_scene.latchExtras = -1;
    g_scene.latchHold = false;
}
void SceneWarpInto(Vehicle v) {
    Ped ped = 0;
    if (!PlayerReady(ped) || !v) return;
    if (g_p2n.warpPed)
        PED::SET_PED_INTO_VEHICLE(ped, v, -1);
}
// The spawn spec (his word, 2026-10-19): the chosen vehicle
// spawns with ENGINE, TRANSMISSION and BRAKES at LEVEL 4 (max
// tier) — those three slots only, nothing else performance-
// modified. Mod-kit first (SET_VEHICLE_MOD_KIT 0 is the
// prerequisite every mod write needs), then each slot at its top
// index clamped to what the model actually carries: level 4 is
// index 3 where the model offers four, its own max where it
// offers fewer. Best-effort by probe, like every scene native.
void SceneApplySpawnSpec(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ProbeDutyNatives();
    if (!g_dutyNat.setModKit || !g_dutyNat.setMod) return;
    VEHICLE::SET_VEHICLE_MOD_KIT(v, 0);
    // dev_ng MOD_TYPE: MOD_ENGINE = 11, MOD_BRAKES = 12,
    // MOD_GEARBOX (transmission) = 13.
    static const int32_t kSpecSlots[3] = {11, 12, 13};
    for (int32_t s = 0; s < 3; ++s) {
        int32_t idx = 3; // level 4
        if (g_dutyNat.numMods) {
            const int32_t n = VEHICLE::GET_NUM_VEHICLE_MODS(
                v, kSpecSlots[s]);
            if (n <= 0) continue;
            if (n - 1 < idx) idx = n - 1;
        }
        VEHICLE::SET_VEHICLE_MOD(v, kSpecSlots[s], idx, false);
    }
}
// The Color row's palette (StarkillerVv, 2026-10-19): named
// standard vehicle colours — the game's own colour indices.
// Primary and secondary are set to the same index: a patrol
// car wears one colour. White stays in the palette as a
// normal entry; the row's DEFAULT stop is not a palette entry
// at all (see the stops below).
struct SceneColorDef { const char* name; int32_t index; };
static const SceneColorDef kSceneColors[] = {
    {"White", 111},         {"Black", 0},  {"Silver", 4},
    {"Grey", 6},            {"Blue", 64},  {"Midnight Blue", 61},
    {"Red", 27},            {"Orange", 38},{"Yellow", 88},
    {"Green", 53},          {"Purple", 145},{"Pink", 135},
};
static const int32_t kSceneColorCount =
    int32_t(sizeof(kSceneColors) / sizeof(kSceneColors[0]));
// The Color row's stops (StarkillerVv, 2026-10-19, superseding
// the always-White default of the selector round): stop 0 is
// "Default" — the car's OWN factory colour, the pair it
// spawned with; stops 1..12 are the palette entries above.
// On Default NO colour write happens anywhere: the preview
// shows its factory pair, and delivery leaves the car's
// colours exactly as they stand. Switching cars resets the
// dial to Default — each car starts in its own factory dress.
constexpr int32_t kSceneColorStops = kSceneColorCount + 1;
const char* SceneColorName(int32_t stop) {
    if (stop <= 0) return "Default";
    if (stop > kSceneColorCount) stop = 1;
    return kSceneColors[stop - 1].name;
}
// Capture a fresh preview's factory colour pair (called from
// GaragePreviewTick at creation, before any paint can land)
// and reset the paint bookkeeping to match: a fresh car wears
// its factory pair, which IS the Default state.
void SceneCaptureFactory(Vehicle v) {
    g_scene.factoryPreview = v;
    g_scene.factoryKnown = false;
    g_scene.colorPreview = v;
    g_scene.colorApplied = 0;
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ProbeDutyNatives();
    if (!g_dutyNat.getColours) return;
    int32_t c1 = 0, c2 = 0;
    VEHICLE::GET_VEHICLE_COLOURS(v, &c1, &c2);
    g_scene.factoryCol1 = c1;
    g_scene.factoryCol2 = c2;
    g_scene.factoryKnown = true;
}
// Put the captured factory pair back on the preview it was
// read from (cycling back to Default after painting it).
void SceneRestoreFactory(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    if (!g_scene.factoryKnown || g_scene.factoryPreview != v)
        return;
    ProbeDutyNatives();
    if (!g_dutyNat.setColours) return;
    VEHICLE::SET_VEHICLE_COLOURS(v, g_scene.factoryCol1,
                                  g_scene.factoryCol2);
}
// Spawn cleaned (StarkillerVv, 2026-10-19): the exact wash
// pair the custody booking hand-over already uses — the car
// comes back FIXED and WASHED (SET_VEHICLE_FIXED +
// SET_VEHICLE_DIRT_LEVEL 0). Applied at preview creation and
// on every delivery path, so what he drives away is spotless.
void SceneWashVehicle(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ProbeDutyNatives();
    if (g_dutyNat.setFixed) VEHICLE::SET_VEHICLE_FIXED(v);
    if (g_dutyNat.setDirt) VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
}
// Paint a car the dialled PALETTE colour (primary + secondary
// alike). On the Default stop this writes NOTHING — Default
// means the car's own colours, untouched. Best-effort by
// probe, like every scene native.
void SceneApplyColor(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    const int32_t stop = g_scene.colorIdx;
    if (stop <= 0) return; // Default: no colour write at all
    ProbeDutyNatives();
    if (!g_dutyNat.setColours) return;
    int32_t i = stop - 1;
    if (i < 0 || i >= kSceneColorCount) i = 0;
    const int32_t c = kSceneColors[i].index;
    VEHICLE::SET_VEHICLE_COLOURS(v, c, c);
}
// Keep the standing preview honest to the dialled stop: a
// fresh preview already wears Default (its factory pair —
// SceneCaptureFactory recorded it and reset the bookkeeping),
// so only a dial move writes: a palette stop paints, a return
// to Default restores the captured factory pair. Mirrors
// SceneSirenTick's engagement bookkeeping.
void SceneColorTick() {
    const Vehicle preview = g_garage.preview;
    const bool live = preview && ENTITY::DOES_ENTITY_EXIST(preview);
    if (!live) {
        g_scene.colorPreview = 0;
        g_scene.colorApplied = -1;
        return;
    }
    if (g_scene.colorPreview != preview)
        SceneCaptureFactory(preview); // defensive: uncaptured car
    if (g_scene.colorApplied == g_scene.colorIdx) return;
    if (g_scene.colorIdx <= 0)
        SceneRestoreFactory(preview);
    else
        SceneApplyColor(preview);
    g_scene.colorApplied = g_scene.colorIdx;
}
// Replay the extras the player dialled onto a car that was NOT
// the preview (the staged-spawn path): only the extras he
// touched, only where the fresh car actually has them.
void SceneApplyPendingExtras(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v) || !g_p2n.setExtra ||
        !g_p2n.extraExists || !g_p2n.extraOn)
        return;
    for (int32_t id = 1; id <= 12; ++id) {
        if (!(g_scene.extraTouched & (1u << id))) continue;
        if (!VEHICLE::DOES_EXTRA_EXIST(v, id)) continue;
        const bool want = (g_scene.extraOn & (1u << id)) != 0;
        const bool cur = VEHICLE::IS_VEHICLE_EXTRA_TURNED_ON(v, id);
        if (cur != want)
            VEHICLE::SET_VEHICLE_EXTRA(v, id, cur);
    }
}
// Deliver the chosen car where it stands — IN THE BAY, at the
// preview's GarageSpawnPosition spot (StarkillerVv, 2026-10-19:
// cars spawn where the preview is; the parking-lot warp-out to
// the station's DropOffPosition pin is REMOVED, and the
// kStationWarps table retired with it). Engine on, player
// seated: the shift goes live in the garage.
void SceneDeliverInBay(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    if (g_p2n.engineOn)
        VEHICLE::SET_VEHICLE_ENGINE_ON(v, true, true, false);
    SceneWarpInto(v);
}
// The Siren row's audition, per tick: the no-stage sentinel is
// silence; a stage engages the preview's siren (muted — the bay
// gets the light
// show, not the noise) and hands the DLS backend a desire for the
// preview model's resolved config at that stage, through the same
// DlsMemSync the instance uses (the instance's sync stands down
// while g_sceneSirenOwnsSync is set — one writer, as ever). A
// model with no DLS config or no siren setting keeps the native
// engagement only: the stock sequencer plays the stock pattern.
void SceneSirenTick() {
    const Vehicle preview = g_garage.preview;
    const bool live = preview && ENTITY::DOES_ENTITY_EXIST(preview);
    if (g_scene.sirenStage < 0) { // kDlsStageOff
        if (g_scene.sirenEngaged >= 0 || g_sceneSirenOwnsSync)
            SceneSirenReset();
        return;
    }
    if (!live) return; // the desire lands when the preview does
    if (g_scene.sirenEngaged != g_scene.sirenStage ||
        g_scene.sirenPreview != preview) {
        if (g_p2n.setSiren) {
            VEHICLE::SET_VEHICLE_SIREN(preview, true);
            if (g_p2n.muteSirens)
                VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(preview, true);
        }
        g_scene.sirenEngaged = g_scene.sirenStage;
        g_scene.sirenPreview = preview;
    }
    int32_t source = 0, sel = 0;
    const DlsCfg* cfg = DlsResolve(g_garage.previewModel, source, sel);
    const int32_t settingId =
        DlsSettingIdForModel(VehicleModelKey(g_garage.previewModel));
    if (cfg && settingId > 0) {
        g_sceneSirenOwnsSync = true;
        DlsMemSync(true, cfg, g_scene.sirenStage, settingId, preview);
    } else if (g_sceneSirenOwnsSync) {
        DlsMemSync(false, nullptr, kDlsStageOff, 0, 0);
        g_sceneSirenOwnsSync = false;
    }
}
// Select & Continue: the chosen car gets the level-4 spawn spec
// and the dialled colour, is washed clean, and is delivered
// IN THE BAY — the player ends seated in it where the preview
// stands, at the station's GarageSpawnPosition (StarkillerVv,
// 2026-10-19; the parking-lot warp-out is gone). Level 4, the
// colour and the wash are applied on EVERY delivery path
// below: (a) claim, (b) existing vehicle, (e) staged spawn
// (in the wantClaim completion). The dialled extras replay
// (SceneApplyPendingExtras) runs on (b) and (e), first in the
// sequence; on (a) they ride along on the claimed preview
// entity itself. On the Color row's Default
// stop the colour step writes nothing at all — the car keeps
// the colours it stands in.
void SceneSelectContinue() {
    const AgencyVehiclesDef& list = SceneList();
    if (list.count <= 0) return;
    int32_t i = g_scene.idx;
    if (i < 0 || i >= list.count) i = 0;
    const uint32_t model = list.items[i].model;
    // (a) The preview IS this vehicle at this station: claim it
    // (its dialled extras and colour ride along on the entity
    // itself), spec it, deliver in the bay.
    if (g_garage.preview && g_garage.previewModel == model &&
        g_garage.previewStation == g_scene.station &&
        ENTITY::DOES_ENTITY_EXIST(g_garage.preview)) {
        GarageClaimPreview();
        SceneApplySpawnSpec(g_garage.vehicle);
        SceneApplyColor(g_garage.vehicle);
        SceneWashVehicle(g_garage.vehicle);
        SceneDeliverInBay(g_garage.vehicle);
        SceneClose();
        return;
    }
    // (b) His current LSPDNX vehicle already is this model:
    // bring it TO the bay first — the delivery is always at the
    // preview spot — then extras, spec, colour, wash, deliver.
    // The extras step is path (e)'s own replay, in (e)'s order
    // (before spec/colour/wash): the tracked car was not the
    // preview, so the dialled extras do not ride along on the
    // entity the way they do on path (a) (AUDIT-G F-G6).
    if (g_garage.vehicle && g_garage.model == model &&
        ENTITY::DOES_ENTITY_EXIST(g_garage.vehicle)) {
        float sx, sy, sz, hd;
        GarageSpawnPos(kStations[g_scene.station], sx, sy, sz, hd);
        ENTITY::SET_ENTITY_COORDS(g_garage.vehicle,
                                  MakeVec(sx, sy, sz), false, false,
                                  false, false);
        ENTITY::SET_ENTITY_HEADING(g_garage.vehicle, hd);
        if (g_p2n.groundVeh)
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_garage.vehicle,
                                                    5.0f);
        SceneApplyPendingExtras(g_garage.vehicle);
        SceneApplySpawnSpec(g_garage.vehicle);
        SceneApplyColor(g_garage.vehicle);
        SceneWashVehicle(g_garage.vehicle);
        SceneDeliverInBay(g_garage.vehicle);
        SceneClose();
        return;
    }
    // (c)/(d) Not ready: say so and stay in the scene.
    if (g_garage.previewStage == 1) {
        Notify("LSPDNX: Vehicle still loading");
        return;
    }
    if (g_garage.previewBlocked) {
        Notify("LSPDNX: That vehicle is unavailable here");
        return;
    }
    // (e) Spawn it through the staged Take path; the scene waits
    // on the claim (GarageTick lands the vehicle AT the bay; the
    // active half of GarageSceneTick specs + colours + delivers
    // it when it arrives).
    GarageDeletePreview();
    GarageRequestSpawn(model, g_scene.station);
    g_scene.wantClaim = model;
}
// Right-justified text (the selector's bottom-right overlay):
// DrawTextF's shape plus SET_TEXT_RIGHT_JUSTIFY + a wrap window
// ending at the draw x, so long names grow leftwards from the
// screen's right edge instead of off it.
void DrawTextR(const char* text, float x, float y, float scale,
               int32_t font, int r, int g, int b) {
    HUD::SET_TEXT_FONT(font);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(r, g, b, 255);
    HUD::SET_TEXT_CENTRE(false);
    HUD::SET_TEXT_RIGHT_JUSTIFY(true);
    HUD::SET_TEXT_WRAP(0.40f, x);
    HUD::SET_TEXT_DROPSHADOW(1, 0, 0, 0, 160);
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
    HUD::SET_TEXT_RIGHT_JUSTIFY(false);
}
void SceneDrawPanel() {
    const AgencyVehiclesDef& list = SceneList();
    const int32_t extraCount = SceneDrawnExtraCount();
    const int32_t count = 4 + extraCount;
    const int32_t colorRow = 2 + extraCount;
    const int32_t sel = g_scene.focus;
    const char* labels[kMenuMaxDisplayRows];
    StrBuf values[kMenuMaxDisplayRows];
    StrBuf extraLabels[12];
    // Title (StarkillerVv, 2026-10-19): "Patrol Vehicle" at
    // hero scale — the welcome screen's 0.72 class. Fit-checked
    // with the tree's own metrics: MenuTextEm("Patrol Vehicle")
    // = 6.169 em against the w - 0.018 = 0.247 budget gives a
    // fit ceiling of 0.247 / (0.034 x 6.169) = 1.178, so 0.72
    // draws unshrunk.
    StrBuf titleBuf;
    titleBuf.Add("Patrol Vehicle");
    int32_t i = g_scene.idx;
    if (i < 0 || i >= list.count) i = 0;
    labels[0] = "Vehicle";
    if (list.count > 0) values[0].Add(list.items[i].name);
    if (g_garage.previewStage == 1) values[0].Add(" (loading)");
    else if (g_garage.previewBlocked)
        values[0].Add(" (unavailable)");
    labels[1] = "Siren";
    if (g_scene.sirenStage < 0) { // kDlsStageOff
        values[1].Add("Off");
    } else {
        values[1].Add("Stage ");
        values[1].Num(g_scene.sirenStage);
    }
    const Vehicle preview = g_garage.preview;
    const bool live = preview && ENTITY::DOES_ENTITY_EXIST(preview);
    int32_t row = 2;
    for (int32_t seen = 0; seen < extraCount; ++seen) {
        const int32_t id = SceneExtraIdAtRow(row);
        if (id > 0) {
            extraLabels[seen].Add("Extra ");
            extraLabels[seen].Num(id);
            labels[row] = extraLabels[seen].buf;
            if (live && g_p2n.extraOn &&
                VEHICLE::IS_VEHICLE_EXTRA_TURNED_ON(preview, id))
                values[row].Add("On");
            else
                values[row].Add("Off");
        } else {
            // Height-latch filler row: the DRAWN count is the
            // standing car's (latched through the swap's
            // completion draw) and this row is past the new
            // car's real extras — an inert blank that exists
            // only so the panel's height never steps. It reads
            // no extra id and carries no value; the input half
            // keys its toggle on SceneExtraIdAtRow too, which
            // is 0 here, so the row can never be toggled.
            labels[row] = "—";
        }
        ++row;
    }
    labels[row] = "Color";
    {
        int32_t ci = g_scene.colorIdx;
        if (ci < 0 || ci >= kSceneColorStops) ci = 0;
        values[row].Add(SceneColorName(ci));
    }
    ++row;
    labels[row] = "Select & Continue";
    // Chrome: this panel renders through DrawMenu's own geometry
    // and palette, exactly — same anchor/width, title band
    // (0.068, chrome blue, font-4 title), hairline, row pitch,
    // and the family's selection treatment (LIGHT band, dark
    // text — StarkillerVv's reference, 2026-10-19). The shipped
    // panel had drifted off-system (thin 0.038 band, dim
    // hairline, blue selection band, accent slider values, a
    // lone hints line); the rows and behaviour are unchanged.
    const float x = 0.045f, w = 0.265f, top = 0.075f;
    const float cx = x + w * 0.5f, labelX = x + 0.010f;
    const float limit = x + w - 0.010f;
    const float firstRowY = top + 0.090f;
    const float lastRowY = firstRowY + float(count - 1) * 0.040f;
    const float bottom = lastRowY + 0.090f;
    GRAPHICS::DRAW_RECT(cx, (top + bottom) * 0.5f, w, bottom - top, 10,
                        14, 20, 215, false);
    GRAPHICS::DRAW_RECT(cx, top + 0.034f, w, 0.068f, 32, 98, 170, 255,
                        false);
    DrawTextF(titleBuf.buf, labelX, top + 0.015f,
              MenuFitScale(titleBuf.buf, 0.72f, w - 0.018f), 4, 255, 255,
              255);
    GRAPHICS::DRAW_RECT(cx, top + 0.0695f, w, 0.003f, 140, 200, 255,
                        255, false);
    for (int32_t i = 0; i < count; ++i) {
        const float rowY = firstRowY + float(i) * 0.040f;
        const bool isSel = i == sel;
        if (isSel) {
            GRAPHICS::DRAW_RECT(cx, rowY, w, 0.038f, 233, 237, 241,
                                255, false);
            GRAPHICS::DRAW_RECT(x + 0.0015f, rowY, 0.003f, 0.038f, 140,
                                200, 255, 255, false);
        }
        const float ty = rowY - 0.012f;
        DrawText(labels[i], labelX, ty,
                 MenuFitScale(labels[i], 0.33f, 0.10f),
                 isSel ? 22 : 225, isSel ? 26 : 232, isSel ? 32 : 238);
        const bool slider = (i == 0 || i == 1 || i == colorRow ||
                             (i >= 2 && i < colorRow &&
                              SceneExtraIdAtRow(i) > 0));
        const int32_t vr = isSel ? 22 : 170, vg = isSel ? 26 : 195,
                      vb = isSel ? 32 : 220;
        if (!slider) {
            const float vs =
                MenuFitScale(values[i].buf, 0.33f, limit - labelX - 0.10f);
            DrawText(values[i].buf,
                     limit - kMenuK * MenuTextEm(values[i].buf) * vs, ty,
                     vs, vr, vg, vb);
            continue;
        }
        // Slider value, DrawMenu's three-piece compose (accent
        // chevrons flanking a plain value), right-anchored.
        const float valEm = MenuTextEm(values[i].buf);
        const float chevEm = MenuCharEm('<');
        const float gapEm = MenuCharEm(' ');
        const float totEm = valEm + 2.0f * (chevEm + gapEm);
        float vs = 0.33f;
        if (totEm > 0.0f) {
            const float fit = (limit - labelX - 0.10f) / (kMenuK * totEm);
            if (fit < vs) vs = fit;
        }
        const float chevW = kMenuK * chevEm * vs;
        const float gapW = kMenuK * gapEm * vs;
        const float valW = kMenuK * valEm * vs;
        const float startX = limit - (chevW + gapW + valW + gapW + chevW);
        const int32_t cr = isSel ? 32 : 140, cg = isSel ? 98 : 200,
                      cb = isSel ? 170 : 255;
        DrawText("<", startX, ty, vs, cr, cg, cb);
        DrawText(values[i].buf, startX + chevW + gapW, ty, vs, vr, vg,
                 vb);
        DrawText(">", startX + chevW + gapW + valW + gapW, ty, vs, cr,
                 cg, cb);
    }
    // Footer in the family's format: the focused row's
    // description line, then the small hints line.
    const char* desc = sel == 0 ? "Choose the vehicle for this shift."
                       : sel == 1
                           ? "Audition a siren stage on the preview."
                           : sel == count - 1
                               ? "Take the vehicle - it is waiting "
                                 "in the bay."
                               : sel == colorRow
                                   ? "Paint the preview - Default "
                                     "keeps its factory colours."
                                   : sel >= 2 && sel < colorRow &&
                                             SceneExtraIdAtRow(sel) <= 0
                                       ? ""
                                       : "Toggle this extra on the preview.";
    const float fb = limit - labelX;
    DrawText(desc, labelX, lastRowY + 0.036f,
             MenuFitScale(desc, 0.25f, fb), 150, 168, 185);
    DrawText("Left/Right: adjust    A: select    B: cancel", labelX,
             lastRowY + 0.066f,
             MenuFitScale("Left/Right: adjust    A: select    "
                          "B: cancel",
                          0.25f, fb),
             150, 168, 185);
    // Bottom-right overlay (his screenshot): the vehicle's display
    // name LARGE in the house title font, the agency's department
    // line under it in the script font (1 = House Script),
    // following the on-duty agency.
    if (list.count > 0) {
        DrawTextR(list.items[i].name, 0.975f, 0.845f, 0.95f, 4, 255,
                  255, 255);
        DrawTextR(kAgencies[g_core.agency & 15].name, 0.975f,
                  0.905f, 0.55f, 1, 214, 224, 234);
    }
}
void GarageSceneTick() {
    ProbeDutyNatives();
    if (!g_scene.active) {
        // Prompt half: duty facility — on duty, on foot, in the
        // garage zone, the roster has vehicles to show.
        if (g_menu.open || StopActive()) return;
        if (!g_core.onDuty) return;
        Ped ped = 0;
        if (!PlayerReady(ped)) return;
        if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return;
        if (kSceneRoster.count <= 0) return;
        int32_t st = -1;
        if (!GarageZoneStation(st)) return;
        DutyPromptLine("~INPUT_FRONTEND_RIGHT~ Vehicle selection");
        if (StopPadJust(kCtrlRight)) SceneOpen(st);
        return;
    }
    // Active half.
    MenuCaptureInput();
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    const int32_t now = MISC::GET_GAME_TIMER();
    if (!ready) {
        if (g_scene.lostAt == 0) g_scene.lostAt = now + 2000;
        if (now > g_scene.lostAt) { SceneClose(); return; }
    } else {
        g_scene.lostAt = 0;
        const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true);
        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        StationGaragePos(kStations[g_scene.station], gx, gy, gz);
        if (Dist3Sq(pos, gx, gy, gz) > 30.0f * 30.0f || !g_core.onDuty) {
            SceneClose();
            return;
        }
    }
    const Vehicle preview = g_garage.preview;
    g_scene.lastPreview = preview;
    // The Siren row's audition follows the dialled stage and the
    // preview's comings and goings.
    SceneSirenTick();
    // The Color row's paint follows the dialled colour and the
    // preview's comings and goings.
    SceneColorTick();
    // A staged spawn the scene asked for has landed (or failed —
    // GarageTick zeroes the stage either way; its feed line said
    // which). The landed car gets the dialled extras replayed,
    // the spawn spec and the dialled colour, and is delivered
    // in the bay it spawned in.
    if (g_scene.wantClaim && g_garage.spawnStage == 0) {
        const uint32_t m = g_scene.wantClaim;
        g_scene.wantClaim = 0;
        if (g_garage.vehicle && g_garage.model == m) {
            SceneApplyPendingExtras(g_garage.vehicle);
            SceneApplySpawnSpec(g_garage.vehicle);
            SceneApplyColor(g_garage.vehicle);
            SceneWashVehicle(g_garage.vehicle);
            SceneDeliverInBay(g_garage.vehicle);
            SceneClose();
            return;
        }
    }
    // Input: Confirm/Cancel arm only while released (the press
    // that opened the scene must not confirm it), then fire on
    // the just-pressed edge — StopPlaceTick's pattern.
    if (!CtrlDown(kCtrlAccept)) g_scene.armConfirm = true;
    if (!CtrlDown(kCtrlCancel)) g_scene.armCancel = true;
    const bool confirmJust =
        g_scene.armConfirm && CtrlJust(kCtrlAccept);
    const bool cancelJust = g_scene.armCancel && CtrlJust(kCtrlCancel);
    if (confirmJust) g_scene.armConfirm = false;
    if (cancelJust) g_scene.armCancel = false;
    // Rows are dynamic (one per existing extra): clamp the focus
    // into the current list every tick — a preview swap can shrink
    // it under the cursor.
    const int32_t rowCount = SceneRowCount();
    if (g_scene.focus < 0) g_scene.focus = 0;
    if (g_scene.focus >= rowCount) g_scene.focus = rowCount - 1;
    if (NavStep(kCtrlUp, g_scene.nextU))
        g_scene.focus = (g_scene.focus + rowCount - 1) % rowCount;
    if (NavStep(kCtrlDown, g_scene.nextD))
        g_scene.focus = (g_scene.focus + 1) % rowCount;
    int32_t dir = 0;
    if (NavStep(kCtrlLeft, g_scene.nextL)) dir = -1;
    if (NavStep(kCtrlRight, g_scene.nextR)) dir = 1;
    const int32_t extraId = SceneExtraIdAtRow(g_scene.focus);
    if (dir != 0) {
        const AgencyVehiclesDef& list = SceneList();
        if (g_scene.focus == 0 && list.count > 0) {
            // Cycling the vehicle retires the audition on the
            // old preview: the new preview starts at the car's
            // default stage (Stage 3, stock), like every car on
            // attach. (SceneSirenReset is a no-op when nothing
            // is engaged, so the call is unconditional — the
            // retire coverage matches the old guarded form at
            // every stage.) The Color row resets to Default
            // with the car — each car starts in its own
            // factory dress.
            g_scene.sirenStage = kDlsStageDefault;
            SceneSirenReset();
            g_scene.colorIdx = 0;
            g_scene.idx =
                (g_scene.idx + dir + list.count) % list.count;
        } else if (g_scene.focus == 1) {
            int32_t src = 0, sel = 0;
            g_scene.sirenStage = DlsStageStep(
                DlsResolve(g_garage.previewModel, src, sel),
                g_scene.sirenStage, dir);
        } else if (g_scene.focus == SceneColorRow()) {
            g_scene.colorIdx =
                (g_scene.colorIdx + dir + kSceneColorStops) %
                kSceneColorStops;
        }
        // An extra row: dir falls through to the toggle below.
    }
    if (extraId > 0 && (confirmJust || dir != 0)) {
        // A toggles an extra; Left/Right on its row toggles it
        // too (a switch has no direction). The native's third
        // parameter is TurnOff, so passing the current state
        // flips it — the shipped scene's pattern. The toggle is
        // recorded for the staged-spawn replay.
        if (preview && ENTITY::DOES_ENTITY_EXIST(preview) &&
            g_p2n.setExtra && g_p2n.extraOn && g_p2n.extraExists &&
            VEHICLE::DOES_EXTRA_EXIST(preview, extraId)) {
            VEHICLE::SET_VEHICLE_EXTRA(
                preview, extraId,
                VEHICLE::IS_VEHICLE_EXTRA_TURNED_ON(preview, extraId));
            const bool on =
                VEHICLE::IS_VEHICLE_EXTRA_TURNED_ON(preview, extraId);
            g_scene.extraTouched |= (1u << extraId);
            if (on)
                g_scene.extraOn |= (1u << extraId);
            else
                g_scene.extraOn &= ~(1u << extraId);
        }
    } else if (confirmJust) {
        if (g_scene.focus == rowCount - 1) {
            SceneSelectContinue();
            return;
        }
        if (g_scene.focus == 0) {
            const AgencyVehiclesDef& list = SceneList();
            if (list.count > 0) {
                g_scene.sirenStage = kDlsStageDefault;
                SceneSirenReset();
                g_scene.colorIdx = 0; // Default, per car (above)
                g_scene.idx = (g_scene.idx + 1) % list.count;
            }
        } else if (g_scene.focus == 1) {
            int32_t src = 0, sel = 0;
            g_scene.sirenStage = DlsStageStep(
                DlsResolve(g_garage.previewModel, src, sel),
                g_scene.sirenStage, 1);
        } else if (g_scene.focus == SceneColorRow()) {
            g_scene.colorIdx =
                (g_scene.colorIdx + 1) % kSceneColorStops;
        }
    }
    if (cancelJust) {
        SceneClose();
        return;
    }
    SceneDrawPanel();
}

// applied id/stage, apply/restore/verify counters, restore health).
// The active id's per-setting rate word, observed live from its
// located block header (kDmRateOff); 0 when no id is active or the
// block is not located/readable. Diagnostic only — the rate is
// per-setting data (150..300 across the fleet), never a gate.
int32_t DlsMemActiveRate() {
    if (!g_dlsMem.apActive || g_dlsMem.apId <= 0) return 0;
    // The rate word lives in the PHYSICAL block the engine
    // wrote (apPhysId — the resolved model-info index), which
    // is not the config id's block on the FIB cars.
    const uint64_t block = DlsMemBlockFor(
        g_dlsMem.apPhysId > 0 ? g_dlsMem.apPhysId : g_dlsMem.apId);
    if (!block) return 0;
    uint8_t hdr[4] = {0, 0, 0, 0};
    if (!DmReadBytes(block + kDmRateOff, 4, hdr)) return 0;
    return int32_t(DmBufU32(hdr, 0));
}


