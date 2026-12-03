#pragma once
#include <stdint.h>

// LSPDNX API — custom native hashes ("LSPDNXnn" ASCII tags, full-entropy
// 64-bit, same pattern as ScriptHookV-NX's own examples). Assigned once,
// frozen: consumers (other NROs, .snb-bound scripts, and LSPDNX's own
// modules) invoke these by hash. This header is the public contract —
// the LSPDNX equivalent of LSPDFR's Functions.cs.
//
// Handler rules (SHVNX): handlers run in native-call context. No WAIT,
// no slow I/O, no game-native calls. They read/write core state or
// queue a command the core tick executes.

namespace LxApi {

// Core / duty
constexpr uint64_t API_VERSION    = 0x4C5350444E583031ULL; // "LSPDNX01" -> int
constexpr uint64_t IS_ON_DUTY     = 0x4C5350444E583032ULL; // "LSPDNX02" -> bool
constexpr uint64_t SET_DUTY       = 0x4C5350444E583033ULL; // "LSPDNX03" (bool) queues
constexpr uint64_t GET_AGENCY     = 0x4C5350444E583034ULL; // "LSPDNX04" -> int (agency table idx)
constexpr uint64_t GET_STATION    = 0x4C5350444E583035ULL; // "LSPDNX05" -> int (station table idx)

// Persona (stored ped records; see Persona.cs field model)
constexpr uint64_t PERSONA_ENSURE = 0x4C5350444E583036ULL; // "LSPDNX06" (ped) -> record slot or -1
constexpr uint64_t PERSONA_GET    = 0x4C5350444E583037ULL; // "LSPDNX07" (ped, field) -> int
constexpr uint64_t PERSONA_SET    = 0x4C5350444E583038ULL; // "LSPDNX08" (ped, field, value) -> bool

// Event journal (polled; mirrors LSPDFR Events.cs names)
constexpr uint64_t EVENT_COUNT    = 0x4C5350444E583039ULL; // "LSPDNX09" -> int (total pushed)
constexpr uint64_t EVENT_GET      = 0x4C5350444E583130ULL; // "LSPDNX10" (index, part) -> int

// API v1 (phase 1: Core/Duty complete) — appended, v0 entries above frozen
constexpr uint64_t SET_AGENCY     = 0x4C5350444E583131ULL; // "LSPDNX11" (agency idx) queues a selection change -> bool
constexpr uint64_t GET_LOADOUT    = 0x4C5350444E583132ULL; // "LSPDNX12" -> int (loadout idx within current agency)
constexpr uint64_t GET_SNAPSHOT_STATE = 0x4C5350444E583133ULL; // "LSPDNX13" -> int (0 none, 1 saved, 2 restored-ok)

// API v2 (phase 3: persona hookup) — appended, everything above frozen
constexpr uint64_t PERSONA_SET_PULLABLE = 0x4C5350444E583134ULL; // "LSPDNX14" (ped, pullable) -> previous pullable 0/1, -1 no record

// SirenEditor bridge (protocol v1, settled 2026-10-30, brief
// 2026-11-13; amendment 1, 2026-11-13, makes it v1.1) —
// appended, everything above frozen. These two hashes are NOT
// the ASCII-tag pattern above: they are FNV-1a-64 of the
// native's name, full-entropy literals pre-checked clear of
// every dev_ng by-hash literal. They are frozen by the
// protocol and must stay byte-identical in SirenEditor (the
// client); see SIRENEDITOR-BRIDGE-BRIEF.md and
// SIRENEDITOR-BRIDGE-AMENDMENT-1.md.
constexpr int32_t BRIDGE_VERSION = 1;
constexpr uint64_t BRIDGE_PING = 0xed6caf865927315fULL; // "LSPDNX_BRIDGE_PING" () -> int (BRIDGE_VERSION; no answer / 0 = not loaded)
// "LSPDNX_BRIDGE_SAVE_CONFIG" (setting, configText[, force]) -> int:
//   > 0  files written (the setting's expansion, all writes ok)
//   0    refused: unknown setting or empty text
//   -1   refused: text too large (hard cap 60 KiB)
//   -2   a write failed mid-expansion (the failed model is logged)
//   -3   confirmation needed (amendment 1): at least one target
//        file already exists and force was 0 — nothing was
//        written; the editor asks, then re-sends with force 1.
// A two-argument call behaves as force = 0. With force set, an
// existing target's old bytes are first copied verbatim to
// dls-<model>.xml.bak (one rolling backup per model); if that
// backup write fails the file is NOT overwritten and the call
// returns -2 — the only copy is never destroyed on a failed
// backup.
constexpr uint64_t BRIDGE_SAVE_CONFIG = 0x85c7615c41847b29ULL;

// PERSONA_GET/SET fields
enum PersonaField {
    PF_READY = 0,       // record generated and readable
    PF_LICENSE = 1,     // ELicenseState: 0 None, 1 Unlicensed, 2 Expired, 3 Valid, 4 Suspended,
                        // 5 Revoked (written by the Records & Court layer only; generation
                        // never yields it and the section 19 detection states stay 0-4).
                        // PERSONA_SET enforces the range: a value outside 0..5 is
                        // rejected (bool false, field untouched, dirty not set)
    PF_WANTED = 2,      // 0/1 flag; PERSONA_SET rejects any other value
    PF_CITATIONS = 3,   // counter, >= 0, no upper bound; PERSONA_SET rejects negatives
    PF_TIMES_STOPPED = 4, // counter, >= 0, no upper bound; PERSONA_SET rejects negatives
    PF_IDENTIFIED = 5,  // 0/1 flag; PERSONA_SET rejects any other value
    PF_GENDER = 6,      // 0 male, 1 female
    PF_FIRST_IDX = 7,   // index into the first-name table (by gender)
    PF_LAST_IDX = 8,    // index into the last-name table
    PF_CONTRABAND = 9,  // bitmask of contraband categories
    PF_PULLABLE = 10,   // CAN_BE_PULLED_OVER opt-out: 1 pullable (default), 0 never a stop target
};

// EVENT_GET parts
enum EventPart { EP_TYPE = 0, EP_A = 1, EP_B = 2 };

// Event types (journal entries: type, a, b)
enum EventType {
    EV_NONE = 0,
    EV_ON_DUTY_CHANGED = 1, // a = on duty 0/1, b = agency idx
    EV_PERSONA_CREATED = 2, // a = ped handle, b = record slot
    EV_AGENCY_CHANGED = 3,  // a = agency idx, b = explicit selection 0/1
    EV_SNAPSHOT_SAVED = 4,  // a = weapon count in snapshot, b = model hash (low bits)
    EV_SNAPSHOT_RESTORED = 5, // a = 1 ok, b = boot recovery 0/1
    EV_STOP_STARTED = 6,    // a = driver ped, b = persona slot (-1 = pool full, unlinked)
    EV_STOP_ENDED = 7,      // a = StopEndWhy value, b = driver ped
    EV_SCENARIO = 8,        // a = outcome (0 comply, 1 flee by car, 2 flee on foot, 3 shoot outcome), b = driver ped
    EV_TICKET = 9,          // a = driver ped, b = persona slot (walk-up citation, phase 3 section 17)
    // Stop The Ped outcomes (phase 3 section 18): a = driver ped,
    // b = result code per event (clean/negative is always 0).
    EV_BREATHALYZER = 10,   // b: 0 sober (0.00), 1 under the limit, 2 over the limit, 3 refused (fail to provide)
    EV_DRUG_SWAB = 11,      // b: 0 negative, 1 positive
    EV_FRISK = 12,          // b: 0 no contraband in the press's
                            // haul, 1 contraband found (DECISION 4:
                            // a haul always turns out items; the
                            // code speaks of contraband only)
    EV_VEHICLE_SEARCH = 13, // b = area * 2 + found (area 0-4, section 20;
                            // section 18's plain 0/1 result encoding is
                            // superseded — the area is part of the result)
    EV_OFFENCE = 14,        // a = offence id (the section 19 table in
                            // main.cpp), b = driver ped — one entry per
                            // offence on an issued citation, right after
                            // that citation's EV_TICKET (Traffic Policer)
    // Records & Court (CompuLite): filings and court outcomes
    // against the durable person records, keyed by persona seed.
    EV_CITATION_FILED = 15, // a = citation idx (compulite tables),
                            // b = subject seed — a pending court
                            // case rides with the citation
    EV_CHARGE_FILED = 16,   // a = charge idx (compulite tables),
                            // b = subject seed
    EV_COURT = 17,          // a = outcome code (0 citation upheld,
                            // 1 charge dismissed, 2 guilty - fine,
                            // 3 guilty - probation, 4 guilty - jail),
                            // b = subject seed
    // Custody (CUSTODY.md): the pipeline after the cuffs.
    EV_ARRESTED = 18,       // a = ped handle, b = 0 detain,
                            // 1 arrest (a tackle completes as 1)
    EV_BOOKED = 19,         // a = subject seed, b = mode
                            // (0 guard hand-over, 1 cells,
                            // 2 prisoner transport delivery)
    // Callouts (CALLOUTS.md): the dispatch lifecycle.
    EV_CALLOUT = 20,        // a = descriptor idx, b = outcome
                            // (0 offered, 1 accepted, 2 resolved,
                            // 3 arrested, 4 escaped, 5 ended,
                            // 6 abandoned, 7 false alarm,
                            // 8 declined)
    // Pursuit (PURSUIT.md): the chase lifecycle.
    EV_PURSUIT = 21,        // a = origin (1 stop flee,
                            // 2 callout chase), b = outcome
                            // (0 started, 1 arrested, 2 lost,
                            // 3 wrecked, 4 given up, 5 dead)
    // Better EMS (BACKUP.md): one incident report per scene.
    EV_EMS = 22,            // a = patients treated (stabilized,
                            // incl. the player), b = transported
                            // | (deceased << 8)
};

} // namespace LxApi
