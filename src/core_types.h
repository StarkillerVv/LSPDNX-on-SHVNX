#pragma once
// LSPDNX shared foundation types (extracted from core.h,
// LSPDNX Phase 2 step 5). Everything here is a plain type
// declaration usable by every unit. Ped / Vehicle / Vector3
// and the other entity typedefs are int32_t-based typedefs
// from the SDK's types.h - they come from the SDK header
// itself (via script.h), never re-declared here.
#include <cstdint>
#include "script.h"

struct PersonaRec {
    int32_t ped = 0;
    uint32_t seed = 0;
    int32_t firstIdx = 0, lastIdx = 0;
    int32_t gender = 0, license = 0, wanted = 0, identified = 0;
    int32_t citations = 0, timesStopped = 0;
    // The firearm traits (the 2026-10-30 design addition):
    // carries = the persona carries a firearm (a seed trait,
    // set in the same generation pass as license/wanted);
    // firearmLicensed = the carrier holds a valid firearm
    // licence. NOT independent dice: a normal carrier always
    // has the licence, so firearmLicensed is 0 for a carrier
    // exactly when his seed sits in the wanted class — the
    // unlicensed carrier is the persona's criminal side by
    // construction (PersonaSeedCarries /
    // PersonaSeedFirearmLicensed, records_computelink.cpp).
    // Seed-derived like the name/DOB: no durable field, no
    // saved-format change — the seed IS the record's key.
    int32_t carries = 0, firearmLicensed = 0;
    uint32_t contraband = 0;
    // Impairment (extended scan X-1, 2026-11-14): the alcohol
    // level (BAC hundredths, 0 = sober) and the drug truth,
    // rolled ONCE in GeneratePersona from the shipped stop
    // distribution and read by every encounter after — the
    // stop, the walk-up contact, the checkpoint and the
    // callouts all read these fields, never their own dice.
    // The DUI checkpoint and the DUI callout variants WRITE
    // forced values through PersonaForceImpairment (the
    // Traffic Policer setter's shape). Live-record only, the
    // carries class: the durable persons layout carries written
    // state (licence / wanted / arrests) that must outlive
    // the session; impairment is a generation trait, exactly
    // as Traffic Policer's per-ped dictionary is session
    // state — no durable field, no saved-format change.
    int32_t impairBac = 0, impairDrugs = 0;
    // Fail-to-provide (his pick 2026-11-14, Traffic
    // Policer's model): rolled with the impairment above at
    // TP's ini rate (FailToProvideChance = 15) — a driver
    // with this trait NEVER gives a valid breath sample, at
    // any encounter (TP rolls the same 15% into a reading of
    // -1 and caches that reading per ped forever; a
    // generation trait is the same fact with one home). The
    // drug swab is NOT coupled — TP's DrugTestKit has no
    // fail mechanic; the refusal is breath-only.
    int32_t impairRefuses = 0;
    // The observed stamp (SF-4, stops audit R-1): set by
    // StopRollImpairment whenever an encounter latches FROM
    // this persona — his impairment truth has been READ by
    // an encounter (tested, questioned, acted on). The
    // checkpoint's force (ChkSeedImpairment) skips a stamped
    // persona: the force is a pre-encounter authoring tool
    // and must never rewrite truth an encounter already
    // observed — its bands (alcohol 8–15 or 3–7) can sober a
    // known drunk as readily as they drunk up a sober man.
    // Live-record only, like the impairment fields above —
    // no durable field, no saved-format change. Slots are
    // reset with PersonaRec{} on reclaim, so a fresh persona
    // always starts unstamped.
    bool impairObserved = false;
    bool used = false, ready = false;
    // CAN_BE_PULLED_OVER opt-out (section 16): true = this ped may
    // be targeted by a traffic stop; false = targeting skips him.
    // Default true on every record, fresh or reserved.
    bool pullable = true;
};

template <int kCap>
struct StrBufT {
    char buf[kCap]{};
    int len = 0;
    bool overflowed = false;
    void Add(const char* s) {
        while (*s) {
            if (len < int(sizeof(buf)) - 1) buf[len++] = *s;
            else overflowed = true;
            ++s;
        }
        buf[len] = '\0';
    }
    void Num(int32_t v) {
        uint32_t u;
        if (v < 0) { Add("-"); u = uint32_t(-(v + 1)) + 1u; }
        else u = uint32_t(v);
        char rev[10];
        int c = 0;
        do { rev[c++] = char('0' + u % 10); u /= 10; } while (u);
        while (c) { if (len < int(sizeof(buf)) - 1) buf[len++] = rev[--c]; else break; }
        if (c) overflowed = true;
        buf[len] = '\0';
    }
    void Hex(uint32_t v) {
        Add("0x");
        for (int shift = 28; shift >= 0; shift -= 4) {
            const uint32_t d = (v >> shift) & 0xFu;
            if (len < int(sizeof(buf)) - 1)
                buf[len++] = char(d < 10 ? '0' + d : 'A' + d - 10);
            else overflowed = true;
        }
        buf[len] = '\0';
    }
    void Hex64(uint64_t v) {
        Add("0x");
        bool started = false;
        for (int shift = 60; shift >= 0; shift -= 4) {
            const uint32_t d = uint32_t((v >> shift) & 0xFu);
            if (d || started || shift == 0) {
                started = true;
                if (len < int(sizeof(buf)) - 1)
                    buf[len++] = char(d < 10 ? '0' + d : 'A' + d - 10);
                else overflowed = true;
            }
        }
        buf[len] = '\0';
    }
};

using StrBuf = StrBufT<640>;
