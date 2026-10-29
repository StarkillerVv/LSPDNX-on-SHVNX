#pragma once
// LSPDNX shared foundation state (extracted from core.h,
// LSPDNX Phase 2 step 5). The core runtime state type, its
// single extern instance, the core-state API prototypes, and
// the two boot-level externs. CoreState embeds PersonaRec
// (core_types.h) and is a plain type: no store bodies live
// here. Definitions: core.cpp.
#include "core_types.h"

struct CoreState {
    bool onDuty = false;
    int32_t bootDuty = 0; // self-test record: 0 = duty persisted off,
                          // 1 = persisted on -> forced off at boot
    int32_t agency = 0;  // kAgencies index
    int32_t station = 4; // kStations index (downtownInterior default)
    int32_t pendingDuty = -1; // -1 none, 0 off, 1 on (queued by handler)
    // Agency / loadout selection (menu + SET_AGENCY). An explicit
    // selection wins over the station-derived agency on duty-on.
    bool agencyExplicit = false;
    int32_t selAgency = 0;
    int32_t loadoutIdx = 0; // within its owning agency (below)
    // The locker Inventory row spans EVERY agency's loadouts
    // (2026-10-19): a pick carries its owning agency for
    // loadout resolution ONLY (DutyLoadoutAgency) — the shift's
    // agency identity stays the standing one above. Session
    // state (the presetModel pattern): set at locker Confirm,
    // cleared when the agency is re-picked and at duty-off
    // (every restore exit + the no-snapshot fallback; the
    // locker abort restore clears it too — AUDIT-G F-G7,
    // 2026-10-20); -1 = the standing agency's own list. NOT
    // persisted: the LXP1 duty record's 8 words are all owned
    // (see DutyStore), so there is no spare word to carry it
    // next to loadoutIdx without a layout change.
    int32_t loadoutAgency = -1;
    int32_t pendingAgency = -1;
    // Character snapshot lifecycle: 0 none, 1 saved, 2 restored-ok.
    int32_t snapshotState = 0;
    // Duty model-swap staging (SET_PLAYER_MODEL is async): 0 idle,
    // 1 = applying duty loadout, 2 = restoring the civilian snapshot.
    int32_t dutyStage = 0;
    uint32_t dutyModel = 0;
    int32_t dutyDeadline = 0;
    bool restoreBoot = false;     // stage 2 is a boot recovery restore
    bool recoveryPending = false; // valid snapshot + off duty at boot
    // Police Locker (Stage 1): the scene captures + saves the
    // civilian snapshot when it OPENS (so the preview can dress
    // the player ped); duty-on from Confirm must not re-capture
    // the preview character as the "civilian".
    bool lockerSnapHeld = false;
    // The locker uniform pick's model, applied as the duty
    // model at the next duty-on (0 = none — the loadout's own
    // ped). Session state, set at Confirm, cleared when the
    // shift ends or the agency changes.
    uint32_t presetModel = 0;
    int32_t presetIdx = -1; // legacy: the named-preset pick
                            // died with the locker Character
                            // row (2026-10-19); always -1 now
    PersonaRec personas[16];
    uint32_t evHead = 0, evTotal = 0;
    int32_t evType[32]{}, evA[32]{}, evB[32]{};
    bool dirty = false;
};

extern int32_t g_civInvalidateFailures;
extern bool g_stationLogDirty;

extern CoreState g_core;
void PushEvent(int32_t type, int32_t a, int32_t b);
PersonaRec* FindPersona(int32_t ped);
int32_t PersonaEnsureSlot(int32_t ped);
int32_t PersonaReclaimPick(const bool used[16], const bool ready[16],
                           const bool exists[16]);
