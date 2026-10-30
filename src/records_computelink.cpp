// LSPDNX — Records, Court, and the CompuTeLink shell.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (records + court + CompuTeLink section).
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "names.h"
#include "compulite_tables.h"

// ============================================================================
// The penal code is Lucianboi's "CompuLite Charge and Citation
// Update" pack, generated into compulite_tables.h (255 charges /
// 22 groups, 118 citations / 9 groups, the StopThePed item pools
// the frisk and vehicle search now draw from). The durable layer
// is two journaled SavedSettings records in the established idiom:
// person records keyed by persona seed (LXP7) and the court
// docket (LXP8). The live persona pool stays the session layer —
// generation OVERLAYS the durable record, filings and court
// outcomes write both layers, and PersonaRec.citations is always
// the record's citation-case count, so the stop readouts and the
// computer can never disagree about a person. Vehicle records are
// a session cache keyed by plate, fed by the same generator the
// stop's Request ID rolls from (section 19), so the stop flow
// and the computer never disagree about a car either.

// ---------- durable records -------------------------------------------------
constexpr int32_t kRecLifeJail = 0xFFFF; // jail word: a life sentence

RecPerson g_recPersons[kRecPersonCap];
RecCase g_recCases[kRecCaseCap];
uint32_t g_recTouchClock = 0;

// Word layouts (each store is one SavedSettings<256> record):
//   persons: w0 = count; slot i at w[1 + i*6]:
//     {seed, gender | wanted<<8, license, suspMonths,
//      timesStopped, touch}
//   docket:  w0 = count; slot i at w[1 + i*5]:
//     {seed, kind<<16 | idx, fine, state, jail<<16 | susp}
void RecPersonsPack(const RecPerson* arr, int32_t count,
                    uint32_t (&w)[256]) {
    for (auto& x : w) x = 0;
    if (count < 0) count = 0;
    if (count > kRecPersonCap) count = kRecPersonCap;
    w[0] = uint32_t(count);
    for (int32_t i = 0; i < count; ++i) {
        uint32_t* s = &w[1 + i * 6];
        s[0] = arr[i].seed;
        s[1] = uint32_t(arr[i].gender) |
               (uint32_t(arr[i].wanted) << 8) |
               (uint32_t(arr[i].arrests & 0xFF) << 16);
        s[2] = uint32_t(arr[i].license);
        s[3] = uint32_t(arr[i].suspMonths);
        s[4] = uint32_t(arr[i].timesStopped);
        s[5] = arr[i].touch;
    }
}
int32_t RecPersonsUnpack(const uint32_t (&w)[256], RecPerson* arr,
                         int32_t cap) {
    int32_t count = int32_t(w[0]);
    if (count < 0) count = 0;
    if (count > cap) count = cap;
    int32_t n = 0;
    for (int32_t i = 0; i < count && n < cap; ++i) {
        const uint32_t* s = &w[1 + i * 6];
        if (s[0] == 0) continue; // a seed is never 0 on a record
        RecPerson& r = arr[n++];
        r.seed = s[0];
        r.gender = int32_t(s[1] & 0xFFu) ? 1 : 0;
        r.wanted = int32_t((s[1] >> 8) & 0xFFu) ? 1 : 0;
        r.arrests = int32_t((s[1] >> 16) & 0xFFu);
        // Validate the raw persisted word before narrowing to signed.
        // A high-bit value must not pass as a negative enum.
        r.license = s[2] <= 5u ? int32_t(s[2]) : 3;
        r.suspMonths = int32_t(s[3]);
        r.timesStopped = int32_t(s[4]);
        r.touch = s[5];
        r.used = true;
    }
    return n;
}
void RecCasesPack(const RecCase* arr, int32_t count,
                  uint32_t (&w)[256]) {
    for (auto& x : w) x = 0;
    if (count < 0) count = 0;
    if (count > kRecCaseCap) count = kRecCaseCap;
    w[0] = uint32_t(count);
    for (int32_t i = 0; i < count; ++i) {
        uint32_t* s = &w[1 + i * 5];
        s[0] = arr[i].seed;
        s[1] = (uint32_t(arr[i].kind) << 16) | uint32_t(arr[i].idx);
        s[2] = uint32_t(arr[i].fine);
        s[3] = uint32_t(arr[i].state);
        s[4] = (uint32_t(arr[i].jail) << 16) | uint32_t(arr[i].susp);
    }
}
int32_t RecCasesUnpack(const uint32_t (&w)[256], RecCase* arr,
                       int32_t cap) {
    int32_t count = int32_t(w[0]);
    if (count < 0) count = 0;
    if (count > cap) count = cap;
    int32_t n = 0;
    for (int32_t i = 0; i < count && n < cap; ++i) {
        const uint32_t* s = &w[1 + i * 5];
        if (s[0] == 0) continue;
        const int32_t kind = int32_t(s[1] >> 16);
        const int32_t idx = int32_t(s[1] & 0xFFFFu);
        if (kind < 0 || kind > 1) continue;
        if (kind == 0 && idx >= kClCitationCount) continue;
        if (kind == 1 && idx >= kClChargeCount) continue;
        RecCase& c = arr[n++];
        c.seed = s[0];
        c.kind = kind;
        c.idx = idx;
        c.fine = int32_t(s[2]);
        // Validate the raw persisted word before narrowing to signed.
        // Reject high-bit/corrupt values rather than accepting negatives.
        c.state = s[3] <= 5u ? int32_t(s[3]) : 0;
        c.jail = int32_t(s[4] >> 16);
        c.susp = int32_t(s[4] & 0xFFFFu);
        c.used = true;
    }
    return n;
}

PersonsStore* g_personsStore = nullptr;
DocketStore* g_docketStore = nullptr;
void RecPersonsSave() { if (g_personsStore) g_personsStore->Save(); }
void RecCasesSave() { if (g_docketStore) g_docketStore->Save(); }

int32_t RecFind(uint32_t seed) {
    if (seed == 0) return -1;
    for (int32_t i = 0; i < kRecPersonCap; ++i)
        if (g_recPersons[i].used && g_recPersons[i].seed == seed)
            return i;
    return -1;
}
int32_t RecPendingFor(uint32_t seed) {
    int32_t n = 0;
    for (const auto& c : g_recCases)
        if (c.used && c.seed == seed && c.state == 0) ++n;
    return n;
}
void RecSyncLog() {
    RecLogState& L = g_recLog;
    L.persons = 0; L.citations = 0; L.charges = 0;
    L.pending = 0; L.decided = 0;
    for (const auto& r : g_recPersons) if (r.used) ++L.persons;
    for (const auto& c : g_recCases) {
        if (!c.used) continue;
        if (c.kind == 0) ++L.citations; else ++L.charges;
        if (c.state == 0) ++L.pending; else ++L.decided;
    }
    g_stationLogDirty = true;
}
// Create-or-find the durable record for a seed. When the store
// is full, the least-recently-touched record with NO pending
// cases is evicted (its decided history goes with it); a store
// full of open cases refuses, and filings fail clean.
int32_t RecEnsure(uint32_t seed, int32_t gender) {
    // G-06/07 Gate B (2026-10-28 gameplay audit): seed 0 is "no
    // seed" everywhere else in the records paths (RecFind,
    // filing, mirroring, the loader) — refuse it here too, as
    // the first test. Without this, a seed-0 persona allocated
    // a durable record no path could ever read back, burning a
    // store slot and a save on every seed-0 generation. Every
    // caller already handles -1 (the store-full refusal).
    if (seed == 0) return -1;
    int32_t slot = RecFind(seed);
    if (slot >= 0) {
        g_recPersons[slot].touch = ++g_recTouchClock;
        return slot;
    }
    slot = -1;
    for (int32_t i = 0; i < kRecPersonCap; ++i)
        if (!g_recPersons[i].used) { slot = i; break; }
    if (slot < 0) {
        uint32_t oldest = 0xFFFFFFFFu;
        for (int32_t i = 0; i < kRecPersonCap; ++i) {
            if (RecPendingFor(g_recPersons[i].seed) > 0) continue;
            if (g_recPersons[i].touch < oldest) {
                oldest = g_recPersons[i].touch;
                slot = i;
            }
        }
        if (slot < 0) return -1;
    }
    RecPerson& r = g_recPersons[slot];
    r = RecPerson{};
    r.used = true;
    r.seed = seed;
    r.gender = gender ? 1 : 0;
    r.touch = ++g_recTouchClock;
    return slot;
}
PersonaRec* RecLivePersona(uint32_t seed) {
    if (seed == 0) return nullptr;
    for (auto& p : g_core.personas)
        if (p.used && p.ready && p.seed == seed) return &p;
    return nullptr;
}
int32_t RecCitationCount(uint32_t seed) {
    int32_t n = 0;
    for (const auto& c : g_recCases)
        if (c.used && c.seed == seed && c.kind == 0) ++n;
    return n;
}
void RecSyncLiveCitations(uint32_t seed) {
    if (PersonaRec* live = RecLivePersona(seed)) {
        live->citations = RecCitationCount(seed);
        g_core.dirty = true;
    }
}
// Generation-time overlay (called from GeneratePersona): an
// existing record WINS over the generated values; a first
// sighting writes the record from them.
void RecOverlayPersona(PersonaRec& p) {
    const int32_t slot = RecFind(p.seed);
    if (slot < 0) {
        const int32_t made = RecEnsure(p.seed, p.gender);
        if (made >= 0) {
            RecPerson& r = g_recPersons[made];
            r.license = p.license;
            r.wanted = p.wanted;
            r.timesStopped = p.timesStopped;
            RecPersonsSave();
            RecSyncLog();
        }
        return;
    }
    const RecPerson& r = g_recPersons[slot];
    p.license = r.license;
    p.wanted = r.wanted;
    p.timesStopped = r.timesStopped;
    p.citations = RecCitationCount(p.seed);
    g_recPersons[slot].touch = ++g_recTouchClock;
}
void RecMirrorStops(const PersonaRec& p) {
    if (!p.ready || p.seed == 0) return;
    const int32_t slot = RecFind(p.seed);
    if (slot < 0) return;
    if (g_recPersons[slot].timesStopped == p.timesStopped) return;
    g_recPersons[slot].timesStopped = p.timesStopped;
    RecPersonsSave();
    RecSyncLog();
}
// Append a case to the docket; when full, the oldest DECIDED
// case is evicted (decided history is archival — pending cases
// are never evicted). -1 when the docket is wall-to-wall pending.
int32_t RecCaseAdd(uint32_t seed, int32_t kind, int32_t idx,
                   int32_t fine) {
    int32_t slot = -1;
    for (int32_t i = 0; i < kRecCaseCap; ++i)
        if (!g_recCases[i].used) { slot = i; break; }
    if (slot < 0) {
        for (int32_t i = 0; i < kRecCaseCap; ++i)
            if (g_recCases[i].used && g_recCases[i].state != 0) {
                slot = i;
                break;
            }
        if (slot < 0) return -1;
    }
    RecCase& c = g_recCases[slot];
    c = RecCase{};
    c.used = true;
    c.seed = seed;
    c.kind = kind;
    c.idx = idx;
    c.fine = fine;
    return slot;
}
// File a citation + its pending court case against a person.
// fineOverride >= 0 files at that fine instead of the citation's
// own (the section 19 path: the fine actually issued). Every
// caller gets the same shape: record ensured, case appended,
// journal entry, docket saved, live citations re-synced.
bool RecFileCitation(uint32_t seed, int32_t citIdx,
                     int32_t fineOverride) {
    if (seed == 0 || citIdx < 0 || citIdx >= kClCitationCount)
        return false;
    if (RecFind(seed) < 0) {
        PersonaRec* live = RecLivePersona(seed);
        const int32_t made = RecEnsure(seed, live ? live->gender : 0);
        if (made < 0) return false;
        if (live) {
            RecPerson& r = g_recPersons[made];
            r.license = live->license;
            r.wanted = live->wanted;
            r.timesStopped = live->timesStopped;
        }
        RecPersonsSave();
    }
    const int32_t fine = fineOverride >= 0 ? fineOverride
                                           : kClCitations[citIdx].fine;
    if (RecCaseAdd(seed, 0, citIdx, fine) < 0) return false;
    PushEvent(LxApi::EV_CITATION_FILED, citIdx, int32_t(seed));
    RecCasesSave();
    RecSyncLiveCitations(seed);
    RecSyncLog();
    return true;
}
bool RecFileCharge(uint32_t seed, int32_t chargeIdx) {
    if (seed == 0 || chargeIdx < 0 || chargeIdx >= kClChargeCount)
        return false;
    if (RecFind(seed) < 0) {
        PersonaRec* live = RecLivePersona(seed);
        const int32_t made = RecEnsure(seed, live ? live->gender : 0);
        if (made < 0) return false;
        if (live) {
            RecPerson& r = g_recPersons[made];
            r.license = live->license;
            r.wanted = live->wanted;
            r.timesStopped = live->timesStopped;
        }
        RecPersonsSave();
    }
    if (RecCaseAdd(seed, 1, chargeIdx, kClCharges[chargeIdx].fine) < 0)
        return false;
    PushEvent(LxApi::EV_CHARGE_FILED, chargeIdx, int32_t(seed));
    RecCasesSave();
    RecSyncLog();
    return true;
}

// ---------- court -------------------------------------------------------------
// Processing resolves a case from its own data. Citations are
// upheld (the fine stands). Charges roll a verdict — 85% guilty
// (v1 choice; without the RNG probe the court reads the case as
// proven, the mod's fail-closed habit) — then sentencing: the
// fine rolls 25-100% of the pack's maximum, probation_chance can
// commute the jail term, the jail term rolls inside the pack's
// range (a life maximum sentences to life), and traffic charges
// additionally roll their license consequences (revoke first —
// it supersedes suspension). Consequences land on the durable
// record AND the live persona when the person is in the world.
constexpr int32_t kCourtGuiltyPct = 85;
struct CourtResult {
    bool ok = false;
    int32_t code = -1;   // the EV_COURT outcome code
    int32_t fine = 0;    // imposed
    int32_t jail = 0;    // months; kRecLifeJail = life
    int32_t susp = 0;    // months
    bool revoked = false;
};
int32_t CompRnd(int32_t lo, int32_t hi) {
    if (hi <= lo) return lo;
    if (!g_sn.randomInt) return (lo + hi) / 2; // probe-less: midpoint
    return lo + MISC::GET_RANDOM_INT_IN_RANGE(0, hi - lo + 1);
}
bool CompRndPct(int32_t pct) {
    if (pct <= 0) return false;
    if (pct >= 100) return true;
    if (!g_sn.randomInt) return true; // probe-less: the roll lands
    return MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < pct;
}
bool RecProcessCase(int32_t slot, CourtResult& out) {
    if (slot < 0 || slot >= kRecCaseCap) return false;
    RecCase& c = g_recCases[slot];
    if (!c.used || c.state != 0) return false;
    out = CourtResult{};
    out.ok = true;
    if (c.kind == 0) {
        c.state = 1; // citation upheld — the fine stands
        out.code = 0;
        out.fine = c.fine;
    } else {
        const ClChargeDef& ch = kClCharges[c.idx];
        if (!CompRndPct(kCourtGuiltyPct)) {
            c.state = 2; // dismissed
            c.fine = 0;
            out.code = 1;
        } else {
            out.fine = (ch.fine * CompRnd(25, 100)) / 100;
            c.fine = out.fine;
            if (CompRndPct(ch.probation)) {
                c.state = 4; // probation commutes the jail term
                out.code = 3;
            } else if (ch.jailMax == -1) {
                c.jail = kRecLifeJail;
                c.state = 5;
                out.code = 4;
                out.jail = kRecLifeJail;
            } else {
                c.jail = CompRnd(ch.jailMin, ch.jailMax);
                out.jail = c.jail;
                if (c.jail > 0) { c.state = 5; out.code = 4; }
                else { c.state = 3; out.code = 2; }
            }
            // Traffic charges: the license pays too.
            if (ch.suspChance >= 0) {
                const int32_t pslot = RecFind(c.seed);
                if (CompRndPct(ch.revokeChance)) {
                    out.revoked = true;
                    if (pslot >= 0) {
                        g_recPersons[pslot].license = 5;
                        g_recPersons[pslot].suspMonths = 0;
                    }
                    if (PersonaRec* live = RecLivePersona(c.seed)) {
                        live->license = 5;
                        g_core.dirty = true;
                    }
                } else if (CompRndPct(ch.suspChance)) {
                    out.susp = CompRnd(ch.suspMin, ch.suspMax);
                    c.susp = out.susp;
                    if (pslot >= 0) {
                        g_recPersons[pslot].license = 4;
                        g_recPersons[pslot].suspMonths = out.susp;
                    }
                    if (PersonaRec* live = RecLivePersona(c.seed)) {
                        live->license = 4;
                        g_core.dirty = true;
                    }
                }
                RecPersonsSave();
            }
        }
    }
    PushEvent(LxApi::EV_COURT, out.code, int32_t(c.seed));
    RecCasesSave();
    RecSyncLog();
    return true;
}
// The store roundtrip check (self-test stage 3): synthetic
// records through the same pack/unpack pair the stores use —
// pure buffer work, the live stores are never touched.
bool RecordsSelfTest() {
    if (kRecPersonCap != 40 || kRecCaseCap != 48) return false;
    RecPerson pin[3];
    pin[0].used = true; pin[0].seed = 123456u; pin[0].gender = 1;
    pin[0].wanted = 1; pin[0].license = 5; pin[0].suspMonths = 7;
    pin[0].timesStopped = 9; pin[0].touch = 42; pin[0].arrests = 3;
    pin[1].used = true; pin[1].seed = 77u; pin[1].gender = 0;
    pin[1].wanted = 0; pin[1].license = 4; pin[1].suspMonths = 24;
    pin[1].timesStopped = 1; pin[1].touch = 43; pin[1].arrests = 0;
    pin[2].used = true; pin[2].seed = 999999u; pin[2].license = 3;
    uint32_t w[256]{};
    RecPersonsPack(pin, 3, w);
    RecPerson pout[kRecPersonCap];
    const int32_t pn = RecPersonsUnpack(w, pout, kRecPersonCap);
    if (pn != 3) return false;
    for (int32_t i = 0; i < 3; ++i) {
        if (pout[i].seed != pin[i].seed ||
            pout[i].gender != pin[i].gender ||
            pout[i].wanted != pin[i].wanted ||
            pout[i].license != pin[i].license ||
            pout[i].suspMonths != pin[i].suspMonths ||
            pout[i].timesStopped != pin[i].timesStopped ||
            pout[i].arrests != pin[i].arrests ||
            pout[i].touch != pin[i].touch)
            return false;
    }
    RecCase cin[3];
    cin[0].used = true; cin[0].seed = 123456u; cin[0].kind = 0;
    cin[0].idx = 45; cin[0].fine = 1500; cin[0].state = 0;
    cin[1].used = true; cin[1].seed = 77u; cin[1].kind = 1;
    cin[1].idx = 254; cin[1].fine = 10000; cin[1].state = 5;
    cin[1].jail = kRecLifeJail; cin[1].susp = 12;
    cin[2].used = true; cin[2].seed = 999999u; cin[2].kind = 1;
    cin[2].idx = 0; cin[2].fine = 250; cin[2].state = 4;
    RecCasesPack(cin, 3, w);
    RecCase cout[kRecCaseCap];
    const int32_t cn = RecCasesUnpack(w, cout, kRecCaseCap);
    if (cn != 3) return false;
    for (int32_t i = 0; i < 3; ++i) {
        if (cout[i].seed != cin[i].seed ||
            cout[i].kind != cin[i].kind ||
            cout[i].idx != cin[i].idx ||
            cout[i].fine != cin[i].fine ||
            cout[i].state != cin[i].state ||
            cout[i].jail != cin[i].jail ||
            cout[i].susp != cin[i].susp)
            return false;
    }
    return true;
}
// A person's display name rides on the same derivation the
// persona pool uses (seed -> first/last indices), so a record
// reads identically in the computer and at the car window.
void RecPersonName(uint32_t seed, int32_t gender, StrBuf& out) {
    const int32_t fi = int32_t(seed % 100u);
    const int32_t li = int32_t((seed / 100u) % 100u);
    out.Add(gender == 1 ? kFirstFemale[fi] : kFirstMale[fi]);
    out.Add(" ");
    out.Add(kLastNames[li]);
}
constexpr const char* kClMonths[12] = {"Jan", "Feb", "Mar", "Apr",
                                       "May", "Jun", "Jul", "Aug",
                                       "Sep", "Oct", "Nov", "Dec"};
// DOB is derived from the seed (no stored field): ages 18-67
// reckoned to the game's 2013, month/day from other seed bits —
// stable for a seed across sessions by construction.
void RecDob(uint32_t seed, int32_t& d, int32_t& m, int32_t& y) {
    y = 2013 - (18 + int32_t(seed % 50u));
    m = int32_t((seed / 7u) % 12u) + 1;
    d = int32_t((seed / 13u) % 28u) + 1;
}
// The firearm traits (the 2026-10-30 design addition), in the
// same seed-derivation idiom as the DOB above: no stored
// field anywhere — GeneratePersona stamps them onto the live
// record in its one pass, and every seed-keyed reader (the
// CompuTeLink persona page) derives them from the seed
// directly. StarkillerVv's generation rule, exactly: carrying
// is a seed trait; licence validity is NOT an independent
// roll — a normal carrier ALWAYS has a valid licence, and the
// unlicensed carrier is the persona's criminal side, read off
// the SAME residue that stamps generation's wanted flag
// (duty.cpp: (h % 11) == 0). Illegal carry therefore exists
// only inside the can-be-wanted population, by construction.
constexpr uint32_t kPersonaCarryMod = 8;     // 1 persona in 8
constexpr uint32_t kPersonaCarryResidue = 5; // carries
constexpr uint32_t kPersonaWantedMod = 11;   // generation's own
bool PersonaSeedCarries(uint32_t seed) {
    return seed != 0 && seed % kPersonaCarryMod == kPersonaCarryResidue;
}
bool PersonaSeedFirearmLicensed(uint32_t seed) {
    return PersonaSeedCarries(seed) && seed % kPersonaWantedMod != 0;
}

// ---------- vehicle records (session cache, keyed by plate) -----------------
// One generator, two readers: Request ID rolls the stop car's
// record into this cache (RecVehiclePublish) or adopts the
// cached truth (RecVehicleAdopt); a computer-first lookup fills
// the cache deterministically from the plate hash — same rates
// as the section 19 roll (insurance ~85%, registration ~90%),
// plus a stolen flag (~4%) the stop never rolls.
CompNatives g_cn;
void ProbeCompNatives() {
    if (g_cn.probed) return;
    g_cn.probed = true;
    g_cn.plateText = nativeIsAvailable(0x80d16db58890b7bcULL); // GET_VEHICLE_NUMBER_PLATE_TEXT
    g_cn.closestPed = nativeIsAvailable(0x72e575062e5d1004ULL); // GET_CLOSEST_PED
    g_cn.closestVeh = nativeIsAvailable(0xfe15feb341652241ULL); // GET_CLOSEST_VEHICLE
    g_cn.regHs = nativeIsAvailable(0x5ccf05d0032b9864ULL);   // REGISTER_PEDHEADSHOT
    g_cn.hsReady = nativeIsAvailable(0x1b28b340344ba310ULL);  // IS_PEDHEADSHOT_READY
    g_cn.hsTxd = nativeIsAvailable(0xe1afe5e1e834bbf0ULL);    // GET_PEDHEADSHOT_TXD_STRING
    g_cn.unregHs = nativeIsAvailable(0x326ed9dd64134d76ULL); // UNREGISTER_PEDHEADSHOT
    g_cn.drawSprite = nativeIsAvailable(0xebf08da37d86cd05ULL); // DRAW_SPRITE
    g_cn.reqTxd = nativeIsAvailable(0xa9911c122b3210b5ULL);  // REQUEST_STREAMED_TEXTURE_DICT
    g_cn.hasTxd = nativeIsAvailable(0x9d4afed2949f7082ULL);  // HAS_STREAMED_TEXTURE_DICT_LOADED
    g_cn.freeTxd = nativeIsAvailable(0x861d35d42cfd2991ULL); // SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED
}
VehRec g_vehRecs[kVehRecCap];
uint32_t PlateHash(const char* s) {
    uint32_t h = 2166136261u; // FNV-1a
    while (*s) { h ^= uint8_t(*s++); h *= 16777619u; }
    return h;
}
bool PlateEq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
// The plate text is the cache key: copy it out of the native
// (the returned pointer is the game's own buffer).
bool VehPlateOf(Vehicle veh, char* out, int32_t cap) {
    out[0] = '\0';
    if (!veh || !g_cn.plateText) return false;
    const char* t = VEHICLE::GET_VEHICLE_NUMBER_PLATE_TEXT(veh);
    if (!t) return false;
    int32_t i = 0;
    while (t[i] && i < cap - 1) { out[i] = t[i]; ++i; }
    out[i] = '\0';
    return i > 0;
}
int32_t VehRecFind(const char* plate) {
    for (int32_t i = 0; i < kVehRecCap; ++i)
        if (g_vehRecs[i].used && PlateEq(g_vehRecs[i].plate, plate))
            return i;
    return -1;
}
void VehRecFillDeterministic(VehRec& r) {
    const uint32_t h = PlateHash(r.plate);
    r.ownerSeed = h;
    r.insValid = (h % 100u) >= 15u;
    r.regValid = ((h / 100u) % 100u) >= 10u;
    r.stolen = ((h / 10000u) % 25u) == 0u;
}
int32_t VehRecSlotFor(const char* plate, uint32_t model) {
    int32_t slot = VehRecFind(plate);
    if (slot >= 0) {
        if (model) g_vehRecs[slot].model = model;
        return slot;
    }
    slot = -1;
    for (int32_t i = 0; i < kVehRecCap; ++i)
        if (!g_vehRecs[i].used) { slot = i; break; }
    if (slot < 0) slot = 0; // cache full: recycle the first slot
    VehRec& r = g_vehRecs[slot];
    r = VehRec{};
    r.used = true;
    int32_t i = 0;
    while (plate[i] && i < 15) { r.plate[i] = plate[i]; ++i; }
    r.plate[i] = '\0';
    r.model = model;
    VehRecFillDeterministic(r);
    return slot;
}
// The stop's Request ID consults the cache BEFORE rolling: a
// car the computer already knows keeps its computer truth.
// The general form takes the vehicle (the doctrine's contact
// roll consults the same cache for the contact's car); the
// stop form is the wrapper the shipped call sites use.
bool RecVehicleAdoptFor(Vehicle veh, bool& ins, bool& reg) {
    ProbeCompNatives();
    char plate[16];
    if (!veh || !VehPlateOf(veh, plate, 16)) return false;
    const int32_t slot = VehRecFind(plate);
    if (slot < 0) return false;
    ins = g_vehRecs[slot].insValid;
    reg = g_vehRecs[slot].regValid;
    return true;
}

// Section 20 standalone: an arbitrary vehicle's record,
// resolved through the cache the plates way — an existing
// record is adopted as-is; a first contact fills one
// deterministically from the plate (VehRecSlotFor), so the
// Vehicle page, a later stop's Request ID and the computer
// can never disagree about the same car. False only when the
// plate itself cannot be read.
bool VehRecInsRegFor(Vehicle veh, bool& ins, bool& reg) {
    ins = true;
    reg = true;
    ProbeCompNatives();
    char plate[16];
    if (!veh || !VehPlateOf(veh, plate, 16)) return false;
    const uint32_t model =
        uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    const int32_t slot = VehRecSlotFor(plate, model);
    ins = g_vehRecs[slot].insValid;
    reg = g_vehRecs[slot].regValid;
    return true;
}
// ... and publishes its own roll into the cache afterwards.
void RecVehiclePublishFor(Vehicle veh, bool ins, bool reg) {
    ProbeCompNatives();
    char plate[16];
    if (!veh || !VehPlateOf(veh, plate, 16)) return;
    const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    const int32_t slot = VehRecSlotFor(plate, model);
    g_vehRecs[slot].insValid = ins;
    g_vehRecs[slot].regValid = reg;
}

void VehOwnerName(const VehRec& r, StrBuf& out) {
    const int32_t gender = int32_t((r.ownerSeed >> 9) & 1u);
    RecPersonName(r.ownerSeed, gender, out);
}
// Section 26's ownership truth for the stop car: the plate
// cache record, resolved the cache's own way — a record the
// computer or a Request ID already made is read as-is, and a
// first consult fills it deterministically from the plate
// hash (VehRecSlotFor), so the driver's ownership answer is
// the same whenever in the stop it is asked and can never
// disagree with the computer's vehicle card. False only when
// the plate itself cannot be read.
bool StopQuestionVehicleOwner(char* ownerName, int32_t ownerCap,
                              bool& stolen) {
    stolen = false;
    if (ownerCap > 0) ownerName[0] = '\0';
    ProbeCompNatives();
    char plate[16];
    // The subject's car: the stop's, or a contact's (the
    // doctrine) — a contact driver answers about his own car
    // off the same cache. A pure ped contact has no car: the
    // question's default ("It's mine") covers it.
    if ((!g_contact.active && !StopActive()) ||
        !VehPlateOf(SubjectVeh(), plate, 16))
        return false;
    const uint32_t model =
        uint32_t(ENTITY::GET_ENTITY_MODEL(SubjectVeh()));
    const int32_t slot = VehRecSlotFor(plate, model);
    stolen = g_vehRecs[slot].stolen;
    StrBuf name;
    VehOwnerName(g_vehRecs[slot], name);
    int32_t i = 0;
    while (name.buf[i] && i < ownerCap - 1) {
        ownerName[i] = name.buf[i];
        ++i;
    }
    if (ownerCap > 0) ownerName[i] = '\0';
    return true;
}

// ---------- the shell ---------------------------------------------------------
// Plain D-pad Up opens CompuLite (his binding): in a police
// vehicle the COMPUTER (large layout), on foot the TABLET (the
// same components in a smaller panel) — one design system, one
// records backend. LB + D-pad Up stays the main menu's press:
// LB held means this opener never fires. On duty only — the
// duty phone suppression frees the D-Pad Up cellphone alias on
// duty, and the opener reads the same disabled-aware ids the
// stop openers use, so the press lands exactly once.
// Chrome is stock-only (his hard constraint: no DLC, no imported
// assets): the commonmenu dictionary's sprites — verified
// against this build's texture census (gradient_bgd,
// header_gradient_script, gradient_nav, shop_arrows_upanddown,
// mp_alerttriangle) — over layered translucent rects, with a
// fullscreen dim behind the panel. If the dictionary fails to
// load, the identical layout renders rect-only. Ped cards carry
// a runtime REGISTER_PEDHEADSHOT portrait, released on every
// exit path. Open/close motion is a ~150 ms fade/slide run in
// the tick; the chrome fades, text joins once the panel is
// mostly in (the text helpers draw at full alpha).
enum ClPage : int32_t {
    kClHome = 0, kClPedList, kClPedCard, kClCitePick, kClCiteItems,
    kClChargePick, kClChargeItems, kClVehList, kClVehCard,
    kClCourt, kClResult
};
// No NSDMIs here on purpose: a member-initializer anywhere in
// this struct makes GCC emit a dynamic initializer for the
// global (the loader forbids init_array) — the zero state IS
// the closed state, and CompOpen sets vehSlot = -1 itself.
struct CompUi {
    bool open, closing;
    int32_t shell; // 0 computer, 1 tablet
    float anim;
    int32_t lastTick;
    int32_t page, sel, scroll;
    int32_t nextUp, nextDown, nextLeft, nextRight;
    uint32_t subjSeed;
    Ped subjPed;
    int32_t pickerGroup;
    int32_t vehSlot;
    Vehicle vehHandle;
    char result[7][128]; // outcome lines; the case line splits
                         // into a name line + a statute-ref line,
                         // so a guilty charge can need 6 (+ room)
    int32_t resultCount;
    int64_t hs;    // live ped headshot handle (0 = none)
    Ped hsPed;
    char hsTxd[64];
    bool txdAsked;
};
CompUi g_comp;
bool CompShellOpen() { return g_comp.open; }

struct ClRow {
    StrBufT<192> label;
    StrBufT<192> value;
    int32_t action = -1; // -1 = inert readout row
    int32_t style = 0;   // 0 = paired (value in the shared value
                         // column), 1 = flow (unbounded label: value
                         // right-aligned in the row's own span)
};
constexpr int32_t kClRowCap = 64; // the largest group is 62
ClRow g_compRows[kClRowCap];
int32_t g_compRowCount = 0;
ClRow& CompRowAdd() {
    ClRow& r = g_compRows[g_compRowCount < kClRowCap
                              ? g_compRowCount++
                              : kClRowCap - 1];
    r.label = StrBufT<192>();
    r.value = StrBufT<192>();
    r.action = -1;
    r.style = 0;
    return r;
}

struct CompSubj { uint32_t seed; Ped ped; int32_t src; };
CompSubj g_compSubj[20];
int32_t g_compSubjCount = 0;
Vehicle g_compVeh[4];
int32_t g_compVehCount = 0;

void CompHeadshotRelease() {
    if (g_comp.hs && g_cn.unregHs)
        PED::UNREGISTER_PEDHEADSHOT(Any(g_comp.hs));
    g_comp.hs = 0;
    g_comp.hsPed = 0;
    g_comp.hsTxd[0] = '\0';
}
void CompHeadshotWant(Ped ped) {
    if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped)) return;
    if (g_comp.hs && g_comp.hsPed == ped) return;
    CompHeadshotRelease();
    if (g_cn.regHs) {
        g_comp.hs = int64_t(PED::REGISTER_PEDHEADSHOT(ped));
        g_comp.hsPed = ped;
    }
}
void CompSubjAdd(uint32_t seed, Ped ped, int32_t src) {
    if (seed != 0)
        for (int32_t i = 0; i < g_compSubjCount; ++i)
            if (g_compSubj[i].seed == seed) return;
    if (g_compSubjCount >= 20) return;
    CompSubj& s = g_compSubj[g_compSubjCount++];
    s.seed = seed;
    s.ped = ped;
    s.src = src;
}
void CompBuildSubjects(Ped officer) {
    g_compSubjCount = 0;
    PersonaRec* self = FindPersona(officer);
    const uint32_t selfSeed =
        self && self->ready ? self->seed : 0;
    if (StopActive()) {
        PersonaRec* p = StopDriverPersona();
        if (p && p->ready) CompSubjAdd(p->seed, p->ped, 0);
        else if (g_stop.driver) CompSubjAdd(0, g_stop.driver, 0);
    }
    if (g_cn.closestPed && officer) {
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(officer, true);
        Ped near = 0;
        if (PED::GET_CLOSEST_PED(c, 35.0f, true, true, &near,
                                 false, false, -1) &&
            near && near != officer) {
            PersonaRec* p = FindPersona(near);
            CompSubjAdd(p && p->ready ? p->seed : 0, near, 1);
        }
    }
    for (auto& p : g_core.personas)
        if (p.used && p.ready && p.ped != officer)
            CompSubjAdd(p.seed, p.ped, 2);
    // Durable-only records (people from earlier sessions), most
    // recently touched first; the officer's own record is not a
    // lookup subject.
    for (int32_t pass = 0; pass < kRecPersonCap; ++pass) {
        int32_t best = -1;
        uint32_t bt = 0;
        for (int32_t i = 0; i < kRecPersonCap; ++i) {
            if (!g_recPersons[i].used) continue;
            if (g_recPersons[i].seed == selfSeed) continue;
            bool listed = false;
            for (int32_t j = 0; j < g_compSubjCount; ++j)
                if (g_compSubj[j].seed == g_recPersons[i].seed)
                    listed = true;
            if (!listed && g_recPersons[i].touch >= bt) {
                bt = g_recPersons[i].touch;
                best = i;
            }
        }
        if (best < 0) break;
        CompSubjAdd(g_recPersons[best].seed, 0, 2);
    }
}
void CompVehAdd(Vehicle v) {
    if (!v) return;
    for (int32_t i = 0; i < g_compVehCount; ++i)
        if (g_compVeh[i] == v) return;
    if (g_compVehCount < 4) g_compVeh[g_compVehCount++] = v;
}
void CompBuildVehicles(Ped officer) {
    g_compVehCount = 0;
    if (StopActive()) CompVehAdd(g_stop.veh);
    CompVehAdd(OfficerVehicle(officer));
    if (g_cn.closestVeh && officer) {
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(officer, true);
        CompVehAdd(VEHICLE::GET_CLOSEST_VEHICLE(c, 25.0f, 0, 71));
    }
}
// The current subject as a record view: the durable record when
// one exists, else the live persona's fields (a record is
// ensured on first filing; the card reads before that).
bool CompSubjRecord(RecPerson& out) {
    CompUi& u = g_comp;
    if (u.subjSeed == 0 && u.subjPed) {
        PersonaRec* p = FindPersona(u.subjPed);
        if (p && p->ready) u.subjSeed = p->seed;
    }
    if (u.subjSeed == 0) return false;
    const int32_t slot = RecFind(u.subjSeed);
    if (slot >= 0) {
        out = g_recPersons[slot];
        return true;
    }
    PersonaRec* live = RecLivePersona(u.subjSeed);
    if (!live) return false;
    out = RecPerson{};
    out.used = true;
    out.seed = live->seed;
    out.gender = live->gender;
    out.wanted = live->wanted;
    out.license = live->license;
    out.timesStopped = live->timesStopped;
    return true;
}
const char* CompCaseItemName(const RecCase& c) {
    return c.kind == 0 ? kClCitations[c.idx].name
                       : kClCharges[c.idx].name;
}
void CompCaseOutcome(const RecCase& c, StrBufT<192>& out) {
    switch (c.state) {
        case 1: out.Add("Upheld $"); out.Num(c.fine); break;
        case 2: out.Add("Dismissed"); break;
        case 3: out.Add("Fine $"); out.Num(c.fine); break;
        case 4: out.Add("Probation"); break;
        case 5:
            out.Add("Jail ");
            if (c.jail == kRecLifeJail) out.Add("LIFE");
            else { out.Num(c.jail); out.Add(" mo"); }
            break;
        default: out.Add("Pending"); break;
    }
}
// Defined with the court outcome builder below; the person
// card's recent-case rows split item names at the same point.
int32_t CompCaseRefAt(const char* item);
void CompBuildRows() {
    CompUi& u = g_comp;
    g_compRowCount = 0;
    switch (u.page) {
        case kClHome: {
            ClRow& r0 = CompRowAdd();
            r0.label.Add("Ped Lookup");
            r0.value.Num(g_recLog.persons);
            r0.value.Add(" on record");
            r0.action = 0;
            ClRow& r1 = CompRowAdd();
            r1.label.Add("Vehicle Lookup");
            r1.action = 1;
            ClRow& r2 = CompRowAdd();
            r2.label.Add("Court");
            r2.value.Num(g_recLog.pending);
            r2.value.Add(" pending");
            r2.action = 2;
            break;
        }
        case kClPedList: {
            if (g_compSubjCount == 0) {
                ClRow& r = CompRowAdd();
                r.label.Add("No subjects yet");
                break;
            }
            for (int32_t i = 0; i < g_compSubjCount; ++i) {
                const CompSubj& s = g_compSubj[i];
                ClRow& r = CompRowAdd();
                r.action = i;
                if (s.seed != 0) {
                    const int32_t slot = RecFind(s.seed);
                    const int32_t gender =
                        slot >= 0 ? g_recPersons[slot].gender
                        : (s.ped ? (FindPersona(s.ped) &&
                                    FindPersona(s.ped)->ready
                                        ? FindPersona(s.ped)->gender
                                        : 0)
                                 : 0);
                    StrBuf name;
                    RecPersonName(s.seed, gender, name);
                    r.label.Add(name.buf);
                    const RecPerson* rp =
                        slot >= 0 ? &g_recPersons[slot] : nullptr;
                    PersonaRec* live = RecLivePersona(s.seed);
                    const int32_t wanted =
                        rp ? rp->wanted : (live ? live->wanted : 0);
                    const int32_t license =
                        rp ? rp->license : (live ? live->license : 3);
                    if (wanted) r.value.Add("WANTED");
                    else r.value.Add(LicenseStateName(license));
                } else {
                    r.label.Add("Identifying...");
                    r.value.Add(s.src == 0 ? "Stop" : "Nearest");
                }
                if (s.seed != 0) {
                    if (s.src == 0) r.value.Add(" · Stop");
                    else if (s.src == 1) r.value.Add(" · Near");
                }
            }
            break;
        }
        case kClPedCard: {
            RecPerson rec;
            if (!CompSubjRecord(rec)) {
                ClRow& r = CompRowAdd();
                r.label.Add("Identifying subject...");
                break;
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("License");
                r.value.Add(LicenseStateName(rec.license));
                if (rec.license == 4 && rec.suspMonths > 0) {
                    r.value.Add(" (");
                    r.value.Num(rec.suspMonths);
                    r.value.Add(" months)");
                }
            }
            {
                // The firearm licence, beside the driver
                // licence (the 2026-10-30 design addition):
                // the driver licence's own state wording — a
                // licensed carrier reads "Valid"; everyone
                // else reads "None", the non-carrier and the
                // unlicensed carrier alike (the illegal state
                // reads as no valid licence, by his rule).
                // Derived from the record's seed — the durable
                // record stores no firearm field.
                ClRow& r = CompRowAdd();
                r.label.Add("Firearm licence");
                r.value.Add(PersonaSeedFirearmLicensed(rec.seed)
                                ? "Valid"
                                : "None");
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Wanted");
                r.value.Add(rec.wanted ? "YES" : "No");
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Times stopped");
                r.value.Num(rec.timesStopped);
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Arrests");
                r.value.Num(rec.arrests);
            }
            int32_t cites = 0, chargesPend = 0, chargesAll = 0;
            for (const auto& c : g_recCases) {
                if (!c.used || c.seed != rec.seed) continue;
                if (c.kind == 0) ++cites;
                else {
                    ++chargesAll;
                    if (c.state == 0) ++chargesPend;
                }
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Citations on record");
                r.value.Num(cites);
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Charges on record");
                r.value.Num(chargesAll);
                if (chargesPend) {
                    r.value.Add(" (");
                    r.value.Num(chargesPend);
                    r.value.Add(" pending)");
                }
            }
            // The three most recent decided cases, newest last
            // filed first (the docket is append-ordered). Each
            // case takes TWO flow rows (2026-10-19, the court
            // census's card find, unparked by his call): as one
            // flow row the unbounded item name shared its span
            // with the right-aligned outcome and fit-shrank —
            // worst case (33.51 em name + prefix against the
            // outcome's width) ~0.30 on the computer and ~0.12
            // on the tablet's 0.241 span. Row one carries the
            // kind prefix + the offence core — the name split
            // at its statute reference (CompCaseRefAt, the
            // court outcome page's device); row two carries
            // the reference as its label and the outcome as its
            // value, so every piece keeps its place and reads
            // at the full 0.38. Fit proof (COMPULITE.md): worst
            // row one = "Chg: " + 27.67 em core = 30.06 em =
            // 0.388 at the full scale against label budgets
            // 0.445 (computer) / 0.505 (tablet wide — the card
            // takes the wide geometry there, see CompDraw);
            // worst reference 8.56 em, worst outcome 6.23 em.
            int32_t shown = 0;
            for (int32_t i = kRecCaseCap - 1; i >= 0 && shown < 3;
                 --i) {
                const RecCase& c = g_recCases[i];
                if (!c.used || c.seed != rec.seed || c.state == 0)
                    continue;
                const char* item = CompCaseItemName(c);
                const int32_t refAt = CompCaseRefAt(item);
                {
                    ClRow& r = CompRowAdd();
                    r.label.Add(c.kind == 0 ? "Cit: " : "Chg: ");
                    if (refAt < 0) {
                        r.label.Add(item);
                    } else {
                        char core[192];
                        int32_t n = 0;
                        while (n < refAt && n < 191) {
                            core[n] = item[n];
                            ++n;
                        }
                        while (n > 0 && core[n - 1] == ' ') --n;
                        core[n] = '\0';
                        r.label.Add(core);
                    }
                    r.style = 1;
                }
                {
                    ClRow& r = CompRowAdd();
                    if (refAt >= 0) r.label.Add(item + refAt);
                    CompCaseOutcome(c, r.value);
                    r.style = 1;
                }
                ++shown;
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("File Citation");
                r.action = 1;
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("File Charge");
                r.action = 2;
            }
            break;
        }
        case kClCitePick:
        case kClChargePick: {
            const bool cites = u.page == kClCitePick;
            const int32_t groups =
                cites ? kClCitationGroupCount : kClChargeGroupCount;
            for (int32_t g = 0; g < groups; ++g) {
                ClRow& r = CompRowAdd();
                r.action = g;
                if (cites) {
                    r.label.Add(kClCitationGroups[g]);
                    r.value.Num(kClCitationGroupFirst[g + 1] -
                                kClCitationGroupFirst[g]);
                } else {
                    r.label.Add(kClChargeGroups[g]);
                    r.value.Num(kClChargeGroupFirst[g + 1] -
                                kClChargeGroupFirst[g]);
                }
            }
            break;
        }
        case kClCiteItems:
        case kClChargeItems: {
            const bool cites = u.page == kClCiteItems;
            const int32_t first =
                cites ? kClCitationGroupFirst[u.pickerGroup]
                      : kClChargeGroupFirst[u.pickerGroup];
            const int32_t last =
                cites ? kClCitationGroupFirst[u.pickerGroup + 1]
                      : kClChargeGroupFirst[u.pickerGroup + 1];
            for (int32_t i = first; i < last; ++i) {
                ClRow& r = CompRowAdd();
                r.action = i;
                if (cites) {
                    r.label.Add(kClCitations[i].name);
                    r.value.Add("$");
                    r.value.Num(kClCitations[i].fine);
                    if (kClCitations[i].arrestable)
                        r.value.Add(" · Arrestable");
                } else {
                    r.label.Add(kClCharges[i].name);
                    r.value.Add("to $");
                    r.value.Num(kClCharges[i].fine);
                }
            }
            break;
        }
        case kClVehList: {
            if (g_compVehCount == 0) {
                ClRow& r = CompRowAdd();
                r.label.Add("No vehicle in reach");
                break;
            }
            for (int32_t i = 0; i < g_compVehCount; ++i) {
                ClRow& r = CompRowAdd();
                r.action = i;
                const uint32_t model =
                    uint32_t(ENTITY::GET_ENTITY_MODEL(g_compVeh[i]));
                const char* mn = VehicleModelName(model);
                r.label.Add(mn ? mn : "unlisted");
                char plate[16];
                if (VehPlateOf(g_compVeh[i], plate, 16))
                    r.value.Add(plate);
            }
            break;
        }
        case kClVehCard: {
            if (u.vehSlot < 0 || !g_vehRecs[u.vehSlot].used) {
                ClRow& r = CompRowAdd();
                r.label.Add("Vehicle record unavailable");
                break;
            }
            const VehRec& vr = g_vehRecs[u.vehSlot];
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Model");
                const char* mn = VehicleModelName(vr.model);
                r.value.Add(mn ? mn : "unlisted");
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Plate");
                r.value.Add(vr.plate);
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Registered owner");
                StrBuf name;
                VehOwnerName(vr, name);
                r.value.Add(name.buf);
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Insurance");
                r.value.Add(vr.insValid ? "Valid" : "NONE");
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Registration");
                r.value.Add(vr.regValid ? "Valid" : "EXPIRED");
            }
            {
                ClRow& r = CompRowAdd();
                r.label.Add("Stolen");
                r.value.Add(vr.stolen ? "REPORTED STOLEN" : "No");
            }
            // One truth: an ALPR read of this plate surfaces on
            // the record, worded exactly as the ALPR feed words
            // it (RADAR-ALPR.md).
            if (vr.alprSet && vr.alprFlag != 0) {
                ClRow& r = CompRowAdd();
                r.label.Add("ALPR");
                r.value.Add(ToolsAlprFlagText(vr.alprFlag));
            }
            if (StopActive() && u.vehHandle == g_stop.veh) {
                PersonaRec* p = StopDriverPersona();
                if (p && p->ready) {
                    ClRow& r = CompRowAdd();
                    r.label.Add("Driver (this stop)");
                    StrBuf name;
                    StopDriverName(*p, name);
                    r.value.Add(name.buf);
                }
            }
            break;
        }
        case kClCourt: {
            bool any = false;
            for (int32_t i = 0; i < kRecCaseCap; ++i) {
                const RecCase& c = g_recCases[i];
                if (!c.used || c.state != 0) continue;
                any = true;
                ClRow& r = CompRowAdd();
                r.action = i;
                const int32_t pslot = RecFind(c.seed);
                StrBuf name;
                RecPersonName(
                    c.seed, pslot >= 0 ? g_recPersons[pslot].gender : 0,
                    name);
                r.label.Add(name.buf);
                r.label.Add(c.kind == 0 ? " — Citation" : " — Charge");
                if (c.kind == 0) {
                    r.value.Add("$");
                    r.value.Num(c.fine);
                } else {
                    r.value.Add("to $");
                    r.value.Num(c.fine);
                }
            }
            if (!any) {
                ClRow& r = CompRowAdd();
                r.label.Add("No pending cases");
            }
            break;
        }
        case kClResult: {
            // Flow rows (2026-10-19): the outcome lines are
            // unbounded readouts — as paired rows the case line
            // was fitted into the 0.287 up to the value column
            // and shrank to ~0.185. Flow gives every line the
            // full span (fit proof at CompCaseRefAt).
            for (int32_t i = 0; i < u.resultCount; ++i) {
                ClRow& r = CompRowAdd();
                r.style = 1;
                r.label.Add(u.result[i]);
            }
            ClRow& r = CompRowAdd();
            r.style = 1;
            r.label.Add("Done");
            r.action = 0;
            break;
        }
    }
    if (u.sel >= g_compRowCount) u.sel = g_compRowCount - 1;
    if (u.sel < 0) u.sel = 0;
}
const char* CompPageTitle() {
    switch (g_comp.page) {
        case kClHome: return "Records & Court";
        case kClPedList: return "Ped Lookup";
        case kClPedCard: return "Person Record";
        case kClCitePick: return "File Citation";
        case kClCiteItems:
            return kClCitationGroups[g_comp.pickerGroup];
        case kClChargePick: return "File Charge";
        case kClChargeItems:
            return kClChargeGroups[g_comp.pickerGroup];
        case kClVehList: return "Vehicle Lookup";
        case kClVehCard: return "Vehicle Record";
        case kClCourt: return "Court — Pending Cases";
        case kClResult: return "Court — Outcome";
    }
    return "CompuTeLink";
}
void CompGoto(int32_t page) {
    CompUi& u = g_comp;
    if (u.page == kClPedCard && page != kClPedCard)
        CompHeadshotRelease();
    u.page = page;
    u.sel = 0;
    u.scroll = 0;
    CompBuildRows();
    if (page == kClPedCard && u.subjPed) CompHeadshotWant(u.subjPed);
}
void CompResultLine(int32_t i, const char* text) {
    CompUi& u = g_comp;
    if (i < 0 || i >= 7) return;
    int32_t n = 0;
    while (text[n] && n < 127) { u.result[i][n] = text[n]; ++n; }
    u.result[i][n] = '\0';
    if (i + 1 > u.resultCount) u.resultCount = i + 1;
}
// The outcome page's case line (2026-10-19, his photo report:
// "Court outcome text too small"). Composed as ONE line,
// "name — item" runs to 45.7 em worst case, and as a paired row
// its label budget was the 0.287 up to the value column, so
// MenuFitScale crushed the line to ~0.185 while every other
// line on the page read at the full 0.38. The penal names end
// in a statute reference — "(VEH § 21719)", "(PEN 192(a)" — so
// the case line now splits there: line 1 keeps the person and
// the offence core, line 2 carries the reference alone, and the
// page's rows draw as flow rows over the full span. Fit proof
// (COMPULITE.md): worst line 1 = 39.90 em = 0.516 at the full
// 0.38 against the 0.656 flow budget; worst reference = 8.56
// em. Returns the byte index where the reference starts, or
// -1 when the name carries none. The token set is the pack's
// own (census over all 373 names: PEN 139, VEH 77, HSC 4,
// INS 3, CIV 1 at the split point; 224 of 373 names split).
int32_t CompCaseRefAt(const char* item) {
    int32_t at = -1;
    for (int32_t i = 0; item[i]; ++i) {
        if (item[i] != '(') continue;
        int32_t j = i + 1, n = 0;
        while (item[j] && ((item[j] >= 'A' && item[j] <= 'Z') ||
                           item[j] == '&' || item[j] == '.')) {
            ++j;
            ++n;
        }
        if (n < 2 || n > 6) continue;
        // Terminator: a space (every table entry) or the first
        // byte of "§" (0xC2) for a directly-suffixed code.
        if (item[j] != ' ' && uint8_t(item[j]) != 0xC2) continue;
        static const char* const kCodes[5] = {"PEN", "VEH", "HSC",
                                              "INS", "CIV"};
        bool code = false;
        for (int32_t t = 0; t < 5 && !code; ++t) {
            int32_t m = 0;
            while (kCodes[t][m] && item[i + 1 + m] == kCodes[t][m])
                ++m;
            code = kCodes[t][m] == '\0' && m == n;
        }
        if (code) at = i; // the LAST statute group owns the split
    }
    if (at <= 0) return -1;
    while (at > 1 && item[at - 1] == '(') --at; // "((VEH …" case
    return at;
}
void CompProcessCourtRow(int32_t slot) {
    CompUi& u = g_comp;
    const RecCase before = g_recCases[slot];
    const int32_t pslot = RecFind(before.seed);
    StrBuf name;
    RecPersonName(before.seed,
                  pslot >= 0 ? g_recPersons[pslot].gender : 0, name);
    CourtResult r;
    if (!RecProcessCase(slot, r)) return;
    u.resultCount = 0;
    int32_t line = 0;
    {
        // The case line, split at the statute reference (see
        // CompCaseRefAt): name + offence core first, the
        // reference on its own line under it.
        const char* item = CompCaseItemName(before);
        const int32_t refAt = CompCaseRefAt(item);
        StrBufT<192> l;
        l.Add(name.buf);
        l.Add(" — ");
        if (refAt < 0) {
            l.Add(item);
        } else {
            char core[192];
            int32_t n = 0;
            while (n < refAt && n < 191) { core[n] = item[n]; ++n; }
            while (n > 0 && core[n - 1] == ' ') --n;
            core[n] = '\0';
            l.Add(core);
        }
        CompResultLine(line++, l.buf);
        if (refAt >= 0) CompResultLine(line++, item + refAt);
    }
    if (before.kind == 0) {
        CompResultLine(line++, "Citation upheld — the fine stands");
        StrBufT<192> l;
        l.Add("Fine due: $");
        l.Num(r.fine);
        CompResultLine(line++, l.buf);
    } else if (r.code == 1) {
        CompResultLine(line++, "Verdict: NOT GUILTY");
        CompResultLine(line++, "Case dismissed — no fine, no sentence");
    } else {
        CompResultLine(line++, "Verdict: GUILTY");
        StrBufT<192> l;
        l.Add("Fine: $");
        l.Num(r.fine);
        CompResultLine(line++, l.buf);
        if (r.code == 3) CompResultLine(line++, "Probation granted");
        else if (r.code == 4) {
            StrBufT<192> j;
            j.Add("Custody: ");
            if (r.jail == kRecLifeJail) j.Add("LIFE");
            else { j.Num(r.jail); j.Add(" months"); }
            CompResultLine(line++, j.buf);
        }
        if (r.revoked) CompResultLine(line++, "Licence REVOKED");
        else if (r.susp > 0) {
            StrBufT<192> s2;
            s2.Add("Licence suspended ");
            s2.Num(r.susp);
            s2.Add(" months");
            CompResultLine(line++, s2.buf);
        }
    }
    CompGoto(kClResult);
}
void CompActivate() {
    CompUi& u = g_comp;
    if (u.sel < 0 || u.sel >= g_compRowCount) return;
    const ClRow& row = g_compRows[u.sel];
    if (row.action < 0) return;
    Ped officer = 0;
    const bool ready = PlayerReady(officer);
    switch (u.page) {
        case kClHome:
            if (row.action == 0) {
                if (ready) CompBuildSubjects(officer);
                CompGoto(kClPedList);
            } else if (row.action == 1) {
                if (ready) CompBuildVehicles(officer);
                CompGoto(kClVehList);
            } else if (row.action == 2) {
                CompGoto(kClCourt);
            }
            break;
        case kClPedList: {
            const CompSubj& s = g_compSubj[row.action];
            u.subjSeed = s.seed;
            u.subjPed = s.ped;
            if (u.subjPed && !ENTITY::DOES_ENTITY_EXIST(u.subjPed))
                u.subjPed = 0;
            CompGoto(kClPedCard);
            break;
        }
        case kClPedCard:
            if (row.action == 1) CompGoto(kClCitePick);
            else if (row.action == 2) CompGoto(kClChargePick);
            break;
        case kClCitePick:
            u.pickerGroup = row.action;
            CompGoto(kClCiteItems);
            break;
        case kClChargePick:
            u.pickerGroup = row.action;
            CompGoto(kClChargeItems);
            break;
        case kClCiteItems: {
            RecPerson rec;
            if (!CompSubjRecord(rec)) { Notify("No subject record"); break; }
            if (RecFileCitation(rec.seed, row.action, -1)) {
                StrBuf m;
                m.Add("Citation filed: ");
                m.Add(kClCitations[row.action].name);
                Notify(m.buf);
            } else {
                Notify("Docket full — citation not filed");
            }
            CompGoto(kClPedCard);
            break;
        }
        case kClChargeItems: {
            RecPerson rec;
            if (!CompSubjRecord(rec)) { Notify("No subject record"); break; }
            if (RecFileCharge(rec.seed, row.action)) {
                StrBuf m;
                m.Add("Charge filed: ");
                m.Add(kClCharges[row.action].name);
                Notify(m.buf);
            } else {
                Notify("Docket full — charge not filed");
            }
            CompGoto(kClPedCard);
            break;
        }
        case kClVehList: {
            Vehicle v = g_compVeh[row.action];
            u.vehHandle = v;
            char plate[16];
            if (VehPlateOf(v, plate, 16)) {
                const uint32_t model =
                    uint32_t(ENTITY::GET_ENTITY_MODEL(v));
                u.vehSlot = VehRecSlotFor(plate, model);
            } else {
                u.vehSlot = -1;
            }
            CompGoto(kClVehCard);
            break;
        }
        case kClCourt:
            CompProcessCourtRow(row.action);
            break;
        case kClResult:
            CompGoto(kClCourt);
            break;
        default: break;
    }
}
void CompBack() {
    CompUi& u = g_comp;
    switch (u.page) {
        case kClHome: u.closing = true; break;
        case kClPedList: case kClVehList: case kClCourt:
            CompGoto(kClHome);
            break;
        case kClPedCard: CompGoto(kClPedList); break;
        case kClCitePick: case kClChargePick:
            CompGoto(kClPedCard);
            break;
        case kClCiteItems: CompGoto(kClCitePick); break;
        case kClChargeItems: CompGoto(kClChargePick); break;
        case kClVehCard: CompGoto(kClVehList); break;
        case kClResult: CompGoto(kClCourt); break;
        default: u.closing = true; break;
    }
}
void CompMove(int32_t dir) {
    CompUi& u = g_comp;
    if (g_compRowCount <= 0) return;
    u.sel += dir;
    if (u.sel < 0) u.sel = g_compRowCount - 1;
    if (u.sel >= g_compRowCount) u.sel = 0;
}
void CompOpen(int32_t shell) {
    CompUi& u = g_comp;
    u.open = true;
    u.closing = false;
    u.shell = shell;
    u.anim = 0.f;
    u.lastTick = MISC::GET_GAME_TIMER();
    u.page = kClHome;
    u.sel = 0;
    u.scroll = 0;
    u.subjSeed = 0;
    u.subjPed = 0;
    u.vehSlot = -1;
    u.vehHandle = 0;
    if (g_cn.reqTxd) {
        GRAPHICS::REQUEST_STREAMED_TEXTURE_DICT("commonmenu", false);
        u.txdAsked = true;
    }
    CompBuildRows();
}
void CompClose() {
    CompUi& u = g_comp;
    CompHeadshotRelease();
    if (u.txdAsked && g_cn.freeTxd)
        GRAPHICS::SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED(
            "commonmenu");
    u.txdAsked = false;
    u.open = false;
    u.closing = false;
    u.anim = 0.f;
}
// Detail line under the list: the highlighted picker's numbers
// on picker pages, the control legend elsewhere.
void CompDetailLine(StrBufT<192>& out) {
    CompUi& u = g_comp;
    if ((u.page == kClCiteItems || u.page == kClChargeItems) &&
        u.sel >= 0 && u.sel < g_compRowCount &&
        g_compRows[u.sel].action >= 0) {
        const int32_t idx = g_compRows[u.sel].action;
        if (u.page == kClCiteItems) {
            const ClCitationDef& c = kClCitations[idx];
            out.Add("Fine $");
            out.Num(c.fine);
            if (c.arrestable) out.Add(" · Arrestable offence");
            return;
        }
        const ClChargeDef& c = kClCharges[idx];
        out.Add("Fine to $");
        out.Num(c.fine);
        out.Add(" · Jail ");
        out.Num(c.jailMin);
        out.Add("–");
        if (c.jailMax == -1) out.Add("life");
        else out.Num(c.jailMax);
        out.Add(" mo · Prob ");
        out.Num(c.probation);
        out.Add("%");
        if (c.suspChance >= 0) {
            out.Add(" · Susp ");
            out.Num(c.suspChance);
            out.Add("% (");
            out.Num(c.suspMin);
            out.Add("–");
            out.Num(c.suspMax);
            out.Add(" mo) · Revoke ");
            out.Num(c.revokeChance);
            out.Add("%");
        }
        return;
    }
    out.Add("Up/Down Select · Left/Right Jump · A Confirm · B Back");
}
void CompRect(float cx, float cy, float w, float h, int32_t r,
              int32_t g, int32_t b, int32_t a) {
    GRAPHICS::DRAW_RECT(cx, cy, w, h, r, g, b, a, false);
}
void CompDraw() {
    CompUi& u = g_comp;
    const float a = u.anim;
    const int32_t aI = int32_t(255.f * a);
    CompRect(0.5f, 0.5f, 1.0f, 1.0f, 4, 6, 10, int32_t(120.f * a));
    const bool comp = u.shell == 0;
    // CompuTeLink rework (2026-10-19, his orders): every text class
    // scaled way up (title 0.52->0.64, page title 0.26->0.34, rows
    // 0.30->0.38, footer 0.22->0.28), the panel grown to carry it,
    // and label/value pairs grouped — values sit in a fixed column
    // in the panel's middle instead of the far edge (flow rows with
    // unbounded labels keep a right-aligned value inside their own
    // span). Every string is drawn through MenuFitScale against
    // its geometric budget, so nothing clips at the new scale; the
    // worst cases were measured against MenuTextEm (longest table
    // name 31.9 em, longest detail line 37.1 em).
    // Tablet filing exception (2026-10-19, his photo report): on
    // the narrow tablet panel the filing pages' paired rows gave
    // their labels only the 0.157 before the value column, so the
    // long group/item names fit-shrank to 0.14–0.26 while the
    // computer (0.287 label budget) read fine. The four filing
    // pages (both pickers, both item lists) therefore render on
    // the tablet at the COMPUTER's panel geometry and a filing
    // value column at 0.450: every group name (worst 17.89 em),
    // item name (worst citation 33.51 em) and value (worst
    // "$2735 · Arrestable", 9.06 em) then draws at the full row
    // base 0.38 — worst-case fit 0.436/(0.034*33.51) = 0.383.
    // Computer pages and the tablet's other pages are untouched.
    const bool filing = u.page == kClCitePick ||
                        u.page == kClCiteItems ||
                        u.page == kClChargePick ||
                        u.page == kClChargeItems;
    // Court pages (2026-10-19, his photo report): the court
    // list's "name — Citation/Charge" labels (worst 15.62 em =
    // 0.202 at the full row scale) outgrow the tablet's narrow
    // paired budget (0.157 — they rendered at ~0.296), and the
    // outcome page's lines need the full flow span, so both
    // court pages take the filing pages' wide geometry on the
    // tablet too. The computer shell is already wide; nothing
    // changes there, and the court value column on the tablet
    // takes the computer's own offset (0.301 below).
    const bool court = u.page == kClCourt || u.page == kClResult;
    // Person card (2026-10-19, unparked census fix): the card's
    // recent-case rows carry unbounded item names beside the
    // identity column, and the tablet's row span beside that
    // column is only 0.241 — no row structure fits the worst
    // name (30.06 em with prefix = 0.388 at the full row scale)
    // in it. The card therefore takes the wide geometry on the
    // tablet too (span 0.521): the two-column layout is
    // unchanged (identity column width and its budgets are
    // shell terms, not panel terms), and the paired rows keep
    // their value column — their values simply gain the span
    // the computer already had.
    const bool wideTab = !comp && (filing || court ||
                                   u.page == kClPedCard);
    const float px = (comp || wideTab) ? 0.150f : 0.290f;
    const float pw = (comp || wideTab) ? 0.70f : 0.42f;
    const float top = (comp ? 0.075f : 0.125f) +
                      (1.0f - a) * (comp ? -0.025f : 0.025f);
    const int32_t visRows = comp ? 9 : 7;
    const bool card = u.page == kClPedCard;
    const float bandH = 0.072f, subH = 0.046f;
    const float rowPitch = 0.050f, rowScale = 0.38f;
    const float rowsY = top + bandH + subH + 0.014f;
    const float footY = rowsY + visRows * rowPitch + 0.010f;
    const float panelH = footY + 0.054f - top;
    // Row content span: full panel on list pages; on the person
    // card the rows live in the RIGHT column beside the identity
    // block (see below).
    const float idColW = comp ? 0.225f : 0.165f;
    const float rowX = px + (card ? idColW : 0.014f);
    const float rowR = px + pw - 0.014f;
    // Paired value column (offset from the row span's left edge).
    // Tablet filing pages push the column right (0.450) so their
    // long labels keep the full row scale (see the note above).
    const float valOff = card ? (comp ? 0.210f : 0.130f)
                              : (comp ? 0.301f
                                      : (filing ? 0.450f
                                                : (court ? 0.301f
                                                         : 0.171f)));
    const bool txd = u.txdAsked && g_cn.hasTxd && g_cn.drawSprite &&
                     GRAPHICS::HAS_STREAMED_TEXTURE_DICT_LOADED(
                         "commonmenu");
    // Panel body: the commonmenu gradient sprite (verified in
    // this build's census) or the rect equivalent.
    if (txd)
        GRAPHICS::DRAW_SPRITE("commonmenu", "gradient_bgd",
                              px + pw * 0.5f, top + panelH * 0.5f,
                              pw, panelH, 0.f, 26, 40, 66,
                              int32_t(235.f * a), false, false);
    else
        CompRect(px + pw * 0.5f, top + panelH * 0.5f, pw, panelH,
             10, 15, 24, int32_t(225.f * a));
    // Title band.
    if (txd)
        GRAPHICS::DRAW_SPRITE("commonmenu", "header_gradient_script",
                              px + pw * 0.5f, top + bandH * 0.5f, pw,
                              bandH, 0.f, 32, 98, 170, aI, false,
                              false);
    else
        CompRect(px + pw * 0.5f, top + bandH * 0.5f, pw, bandH, 32, 98,
             170, aI);
    // Sub-bar: page title strip.
    if (txd)
        GRAPHICS::DRAW_SPRITE("commonmenu", "gradient_nav",
                              px + pw * 0.5f, top + bandH + subH * 0.5f,
                              pw, subH, 0.f, 140, 200, 255,
                              int32_t(70.f * a), false, false);
    CompRect(px + pw * 0.5f, top + bandH + subH * 0.5f, pw, subH, 13, 20,
         32, int32_t(160.f * a));
    if (a <= 0.35f) return; // text joins once the panel is in
    DrawTextF("COMPUTELINK", px + 0.016f, top + 0.009f, 0.64f, 4,
              255, 255, 255);
    {
        const char* shellName =
            comp ? "PATROL COMPUTER" : "TABLET";
        const float sw =
            MenuTextEm(shellName) * kMenuK * 0.30f;
        DrawText(shellName, px + pw - 0.014f - sw, top + 0.023f,
                 0.30f, 190, 220, 250);
    }
    DrawText(CompPageTitle(), px + 0.016f, top + bandH + 0.008f,
             MenuFitScale(CompPageTitle(), 0.34f, pw - 0.032f), 170,
             205, 240);
    // Ped card identity column (the rework's two-column card):
    // BIG portrait, name and DOB stacked in the LEFT column; the
    // record rows render beside it in the right column.
    if (card) {
        RecPerson rec;
        const bool have = CompSubjRecord(rec);
        const float bw = comp ? 0.118f : 0.088f;
        const float bh = bw * 1.777f;
        const float bx = px + 0.014f, by = rowsY;
        const float colBudget = idColW - 0.026f;
        CompRect(bx + bw * 0.5f, by + bh * 0.5f, bw, bh, 24, 32, 46, aI);
        bool shot = false;
        if (u.hs && g_cn.hsReady && g_cn.hsTxd && g_cn.drawSprite &&
            PED::IS_PEDHEADSHOT_READY(Any(u.hs))) {
            if (!u.hsTxd[0]) {
                const char* t =
                    PED::GET_PEDHEADSHOT_TXD_STRING(Any(u.hs));
                if (t) {
                    int32_t i = 0;
                    while (t[i] && i < 63) {
                        u.hsTxd[i] = t[i];
                        ++i;
                    }
                    u.hsTxd[i] = '\0';
                }
            }
            if (u.hsTxd[0]) {
                GRAPHICS::DRAW_SPRITE(u.hsTxd, u.hsTxd,
                                      bx + bw * 0.5f, by + bh * 0.5f,
                                      bw, bh, 0.f, 255, 255, 255, aI,
                                      false, false);
                shot = true;
            }
        }
        if (!shot && have) {
            StrBuf nm;
            RecPersonName(rec.seed, rec.gender, nm);
            char initial[2] = {nm.buf[0], '\0'};
            const float iw =
                MenuTextEm(initial) * kMenuK * 0.62f;
            DrawText(initial, bx + (bw - iw) * 0.5f,
                     by + bh * 0.32f, 0.62f, 140, 170, 205);
        }
        if (have) {
            StrBuf nm;
            RecPersonName(rec.seed, rec.gender, nm);
            DrawTextF(nm.buf, bx, by + bh + 0.014f,
                      MenuFitScale(nm.buf, 0.52f, colBudget), 4, 255,
                      255, 255);
            int32_t d, m, y;
            RecDob(rec.seed, d, m, y);
            StrBufT<192> dob;
            dob.Add("DOB ");
            dob.Num(d);
            dob.Add(" ");
            dob.Add(kClMonths[m - 1]);
            dob.Add(" ");
            dob.Num(y);
            dob.Add(" · Age ");
            dob.Num(2013 - y);
            dob.Add(rec.gender == 1 ? " · Female" : " · Male");
            DrawText(dob.buf, bx, by + bh + 0.072f,
                     MenuFitScale(dob.buf, 0.34f, colBudget), 190,
                     210, 235);
            if (rec.wanted) {
                const char* wt = "WANTED — active warrant";
                const float ws =
                    MenuFitScale(wt, 0.34f, colBudget);
                DrawText(wt, bx, by + bh + 0.118f, ws, 255, 90, 80);
                if (txd)
                    GRAPHICS::DRAW_SPRITE(
                        "commonmenu", "mp_alerttriangle",
                        bx + MenuTextEm(wt) * kMenuK * ws + 0.012f,
                        by + bh + 0.134f, 0.018f, 0.032f, 0.f, 255,
                        120, 100, aI, false, false);
            }
        } else {
            DrawText("Identifying subject...", bx, by + 0.02f,
                     MenuFitScale("Identifying subject...", 0.36f,
                                  colBudget),
                     190, 210, 235);
        }
    }
    // Rows window.
    if (u.sel < u.scroll) u.scroll = u.sel;
    if (u.sel >= u.scroll + visRows) u.scroll = u.sel - visRows + 1;
    if (u.scroll < 0) u.scroll = 0;
    for (int32_t i = 0; i < visRows; ++i) {
        const int32_t row = u.scroll + i;
        if (row >= g_compRowCount) break;
        const ClRow& r = g_compRows[row];
        const float y = rowsY + i * rowPitch;
        const bool selRow = row == u.sel;
        if (selRow) {
            CompRect((rowX + rowR) * 0.5f - 0.003f, y + 0.021f,
                     rowR - rowX + 0.010f, 0.042f, 32, 98, 170,
                     int32_t(200.f * a));
            CompRect(rowX - 0.006f, y + 0.021f, 0.004f, 0.042f, 140,
                 200, 255, aI);
        }
        const bool inert = r.action < 0;
        const int32_t lr = selRow ? 255 : (inert ? 170 : 235);
        const int32_t lg = selRow ? 255 : (inert ? 188 : 240);
        const int32_t lb = selRow ? 255 : (inert ? 205 : 250);
        const bool hasVal = r.value.buf[0] != '\0';
        if (r.style == 1) {
            // Flow row: value right-aligned in the row's own span,
            // label fitted into what remains.
            float vs = rowScale;
            float vw = 0.0f;
            if (hasVal) {
                vs = MenuFitScale(r.value.buf, rowScale, rowR - rowX);
                vw = MenuTextEm(r.value.buf) * kMenuK * vs;
            }
            DrawText(r.label.buf, rowX, y,
                     MenuFitScale(r.label.buf, rowScale,
                                  rowR - rowX - vw - 0.016f),
                     lr, lg, lb);
            if (hasVal)
                DrawText(r.value.buf, rowR - vw, y, vs, lr, lg, lb);
        } else {
            // Paired row: the value sits in the shared column in
            // the middle of the span, right after the labels.
            DrawText(r.label.buf, rowX, y,
                     MenuFitScale(r.label.buf, rowScale,
                                  valOff - 0.014f),
                     lr, lg, lb);
            if (hasVal)
                DrawText(r.value.buf, rowX + valOff, y,
                         MenuFitScale(r.value.buf, rowScale,
                                      rowR - rowX - valOff),
                         lr, lg, lb);
        }
    }
    if (txd && g_compRowCount > visRows)
        GRAPHICS::DRAW_SPRITE("commonmenu", "shop_arrows_upanddown",
                              px + pw - 0.016f,
                              rowsY + visRows * rowPitch * 0.5f,
                              0.014f, 0.025f, 0.f, 170, 205, 240, aI,
                              false, false);
    // Footer: detail / legend band.
    if (txd)
        GRAPHICS::DRAW_SPRITE("commonmenu", "gradient_nav",
                              px + pw * 0.5f, footY + 0.022f, pw,
                              0.044f, 0.f, 140, 200, 255,
                              int32_t(50.f * a), false, false);
    CompRect(px + pw * 0.5f, footY + 0.022f, pw, 0.044f, 13, 20, 32,
         int32_t(140.f * a));
    {
        StrBufT<192> detail;
        CompDetailLine(detail);
        DrawText(detail.buf, px + 0.014f, footY + 0.009f,
                 MenuFitScale(detail.buf, 0.28f, pw - 0.028f), 150,
                 175, 200);
    }
}
// The opener press: D-pad Up on the same three ids the stop
// openers read (frontend up, cellphone up, phone), groups 0+2,
// normal + disabled — on duty the phone ids are disabled every
// frame (DutyPhoneTick), off duty the shell never opens.
bool CompUpJust() {
    return StopPadJust(kCtrlUp) || StopPadJust(kCtrlCellphoneUp) ||
           StopPadJust(kCtrlPhone);
}
void CompuLiteTick() {
    ProbeCompNatives();
    CompUi& u = g_comp;
    if (u.open) {
        MenuCaptureInput();
        const int32_t now = MISC::GET_GAME_TIMER();
        int32_t dt = now - u.lastTick;
        if (dt < 0) dt = 0;
        if (dt > 60) dt = 60;
        u.lastTick = now;
        u.anim += (u.closing ? -float(dt) : float(dt)) / 150.f;
        if (u.anim > 1.f) u.anim = 1.f;
        if (u.anim < 0.f) u.anim = 0.f;
        if (u.closing && u.anim <= 0.f) {
            CompClose();
            return;
        }
        if (!u.closing && u.anim > 0.5f) {
            if (NavStep(kCtrlUp, u.nextUp)) CompMove(-1);
            if (NavStep(kCtrlDown, u.nextDown)) CompMove(1);
            if (NavStep(kCtrlLeft, u.nextLeft)) CompMove(-5);
            if (NavStep(kCtrlRight, u.nextRight)) CompMove(5);
            if (CtrlJust(kCtrlAccept)) CompActivate();
            if (CtrlJust(kCtrlCancel)) CompBack();
            // A subject ped who despawns takes his headshot
            // registration with him.
            if (u.page == kClPedCard && u.subjPed &&
                !ENTITY::DOES_ENTITY_EXIST(u.subjPed)) {
                u.subjPed = 0;
                CompHeadshotRelease();
                CompBuildRows();
            }
        }
        CompDraw();
        return;
    }
    if (!g_core.onDuty) return;
    // MG-menu gate (2026-10-19, the mgprobe verdict —
    // COMPULITE.md): pad-disable state is SHARED across
    // scripts on this port. While the MG menu (ragemenu) is
    // open it disables D-pad Up (188) in groups 0 and 2 every
    // frame, and IS_CONTROL_ENABLED reports that here (raw
    // 1 = enabled, 0 = disabled — the hardware log resolved
    // the semantics against dev_ng's PURPOSE line). LSPDNX's
    // own disables of 188 come only from MenuCaptureInput,
    // which runs solely in states this branch already stands
    // down for (own menu open / selector scene / placement /
    // this shell open — the full census is in COMPULITE.md),
    // so a disabled 188 at this point means another UI owns
    // the pad: the press is navigation there, not an opener.
    // 172 and 27 are NEVER gate terms — DutyPhoneTick
    // disables those itself on duty, so gating on them
    // would kill the opener outright.
    const bool mgOwnsPad = !PAD::IS_CONTROL_ENABLED(0, kCtrlUp) ||
                           !PAD::IS_CONTROL_ENABLED(2, kCtrlUp);
    if (g_menu.open || g_tm.placing || g_scene.active ||
        g_place.active || FleetTestActive())
        return;
    if (CtrlDown(kCtrlLb)) return; // LB + Up is the main menu
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    if (!CompUpJust()) return;
    if (mgOwnsPad) {
        // Suppressed by the gate: silent in-game, one
        // stations.txt line per press (the retest's proof).
        CompGateLogPush(MISC::GET_GAME_TIMER());
        return;
    }
    Vehicle veh = OfficerVehicle(ped);
    if (veh) {
        const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
        if (!DlsFleetFor(VehicleModelKey(model))) {
            Notify("CompuTeLink - police vehicles only");
            return;
        }
        CompOpen(0);
    } else {
        CompOpen(1);
    }
}

