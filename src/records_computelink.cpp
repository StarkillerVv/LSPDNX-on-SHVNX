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
// is two journaled SavedSettings chunk chains in the established idiom:
// person records keyed by persona seed and the court
// docket (RECCAP chunked stores — see records.h). The live persona pool stays the session layer —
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
uint32_t g_recStoreWords[kRecPersonWords];
uint32_t g_recCaseStoreWords[kRecCaseWords];
RecPerson g_recPackTmp[kRecPersonCap];
RecCase g_recCaseTmp[kRecCaseCap];

// Word layouts (each store is one logical word array of
// kRecPersonWords / kRecCaseWords words, carried on disk by
// journaled SavedSettings<256> chunk records — persons over
// kRecStoreChunks chunks, the docket over kRecCaseChunks
// (11 since CFIX-SCHED) — PersonsStore / DocketStore in
// core.h):
//   persons (layout v3, RECCAP 2026-11-16; the per-record
//     field encoding is layout v2's, B7 2026-11-14): w0 =
//     count; slot i at w[1 + i*6]:
//     {seed, gender | wanted<<8 | arrests<<16,
//      license | suspMonths<<8 | suspPrev<<24,
//      suspExpirySec, timesStopped, touch}
//     w[words-3] = kPersonsLayoutV3 (the seal marker);
//     w[words-2] = the CRC32 seal over w[0 .. words-2);
//     w[words-1] = the play clock (g_playClockSec). Words
//     past the last slot stay spare, zeroed as before.
//   docket (layout v3, CFIX-SCHED 2026-11-16): w0 = count;
//     slot i at w[1 + i*6]:
//     {seed, kind<<16 | idx, fine, state | filedAt<<3
//      (CF-10), jail<<16 | susp, publishAt}
//     w[words-3] = kDocketLayoutV3, w[words-2] = the same
//     CRC seal, w[words-1] spare. (Layout v2 was RECCAP's
//     5-word form; a v2 docket is refused whole by the v3
//     marker — see the kRecCaseChunks note in records.h.)
//   Pre-RECCAP saves (the single-record 256-word LXP7/LXP8
//   stores, and the pre-B7 legacy persons layout inside
//   them) are NOT carried over: the chunk tags, filenames
//   and schema leave the old files unreachable, and the
//   user wiped his saves for this build by his own order
//   (2026-11-16). Unpack requires the seal — anything else
//   decodes as an empty store, never a misread.
uint32_t g_playClockSec = 0;
void RecPersonsPack(const RecPerson* arr, int32_t count,
                    uint32_t (&w)[kRecPersonWords]) {
    for (auto& x : w) x = 0;
    if (count < 0) count = 0;
    if (count > kRecPersonCap) count = kRecPersonCap;
    w[0] = uint32_t(count);
    for (int32_t i = 0; i < count; ++i) {
        uint32_t* s = &w[1 + i * 6];
        s[0] = arr[i].seed;
        s[1] = uint32_t(arr[i].gender) |
               (uint32_t(arr[i].wanted) << 8) |
               (uint32_t(arr[i].arrests & 0xFF) << 16) |
               (uint32_t(arr[i].bookedUncounted ? 1 : 0) << 24);
        int32_t months = arr[i].suspMonths;
        if (months < 0) months = 0;
        if (months > 0xFFFF) months = 0xFFFF;
        s[2] = uint32_t(arr[i].license & 0xFF) |
               (uint32_t(months) << 8) |
               (uint32_t(arr[i].suspPrev & 0xFF) << 24);
        s[3] = arr[i].suspExpirySec;
        s[4] = uint32_t(arr[i].timesStopped);
        s[5] = arr[i].touch;
    }
    w[kRecPersonWords - 3] = kPersonsLayoutV3;
    w[kRecPersonWords - 1] = g_playClockSec;
    w[kRecPersonWords - 2] = ScriptHook::Util::Crc32(
        w, (kRecPersonWords - 2) * sizeof(uint32_t));
}
int32_t RecPersonsUnpack(const uint32_t (&w)[kRecPersonWords],
                         RecPerson* arr, int32_t cap) {
    // The seal gates everything: a payload without the v3
    // marker, or whose CRC does not match its words, decodes
    // as an empty store — a torn chunk assembly or a foreign
    // payload is refused whole, never misread field by field.
    if (w[kRecPersonWords - 3] != kPersonsLayoutV3) return 0;
    if (ScriptHook::Util::Crc32(
            w, (kRecPersonWords - 2) * sizeof(uint32_t)) !=
        w[kRecPersonWords - 2])
        return 0;
    g_playClockSec = w[kRecPersonWords - 1];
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
        r.bookedUncounted = int32_t((s[1] >> 24) & 1u);
        // Validate the raw persisted fields before narrowing
        // to signed. A high-bit value must not pass as a
        // negative enum.
        const uint32_t lic = s[2] & 0xFFu;
        r.license = lic <= 5u ? int32_t(lic) : 3;
        r.suspMonths = int32_t((s[2] >> 8) & 0xFFFFu);
        const uint32_t prev = (s[2] >> 24) & 0xFFu;
        r.suspPrev = prev <= 5u ? int32_t(prev) : 3;
        r.suspExpirySec = s[3];
        r.timesStopped = int32_t(s[4]);
        r.touch = s[5];
        r.used = true;
    }
    return n;
}
// The play clock (Decision 2): played seconds accumulate from
// the game timer, whose own behaviour is the "actually
// playing" test — it freezes while the pause menu is up (the
// Run loop never reaches this tick then), across loading and
// through the MP transition, so none of those count. A delta
// over one second is a seam (a load/teleport/session edge),
// not play, and is dropped whole rather than clamped into
// the count. The clock persists inside the persons words, so
// it rides every persons save; the tick additionally saves
// the persons store once per accumulated minute so a long
// quiet session's play time is not lost on exit.
void PlayClockTick() {
    static int32_t s_lastTimer = -1;
    static uint32_t s_ms = 0;
    static uint32_t s_savedAtSec = 0;
    const int32_t now = MISC::GET_GAME_TIMER();
    if (s_lastTimer < 0) { s_lastTimer = now; return; }
    int32_t d = now - s_lastTimer;
    s_lastTimer = now;
    if (d < 0 || d > 1000) d = 0;
    s_ms += uint32_t(d);
    bool ticked = false;
    while (s_ms >= 1000) { s_ms -= 1000; ++g_playClockSec; ticked = true; }
    // CFIX-SCHED: the court publication poll rides the same
    // one-second beat (it self-limits to due cases; a closed
    // game's backlog is due at the first beat after boot).
    if (ticked) CourtPublishPoll();
    if (g_playClockSec - s_savedAtSec >= 60) {
        s_savedAtSec = g_playClockSec;
        RecPersonsSave();
    }
}
void RecCasesPack(const RecCase* arr, int32_t count,
                  uint32_t (&w)[kRecCaseWords]) {
    for (auto& x : w) x = 0;
    if (count < 0) count = 0;
    if (count > kRecCaseCap) count = kRecCaseCap;
    w[0] = uint32_t(count);
    for (int32_t i = 0; i < count; ++i) {
        uint32_t* s = &w[1 + i * 6];
        s[0] = arr[i].seed;
        s[1] = (uint32_t(arr[i].kind) << 16) | uint32_t(arr[i].idx);
        s[2] = uint32_t(arr[i].fine);
        // CF-10: state in the low 3 bits, the filed stamp in
        // the spare bits above (clamped to the field's
        // range — 2^29 play-seconds is ~17 years of play).
        s[3] = uint32_t(arr[i].state) |
               ((arr[i].filedAt > 0x1FFFFFFFu ? 0x1FFFFFFFu
                                              : arr[i].filedAt)
                << 3);
        s[4] = (uint32_t(arr[i].jail) << 16) | uint32_t(arr[i].susp);
        // CFIX-SCHED: the publish stamp gets its own word —
        // the 6th word per case is what grew the docket
        // chain to 11 chunks.
        s[5] = arr[i].publishAt;
    }
    w[kRecCaseWords - 3] = kDocketLayoutV3;
    w[kRecCaseWords - 2] = ScriptHook::Util::Crc32(
        w, (kRecCaseWords - 2) * sizeof(uint32_t));
}
int32_t RecCasesUnpack(const uint32_t (&w)[kRecCaseWords],
                       RecCase* arr, int32_t cap) {
    // The seal gates everything, exactly as the persons
    // store: no marker or a CRC mismatch decodes as an empty
    // docket, never a misread.
    if (w[kRecCaseWords - 3] != kDocketLayoutV3) return 0;
    if (ScriptHook::Util::Crc32(
            w, (kRecCaseWords - 2) * sizeof(uint32_t)) !=
        w[kRecCaseWords - 2])
        return 0;
    int32_t count = int32_t(w[0]);
    if (count < 0) count = 0;
    if (count > cap) count = cap;
    int32_t n = 0;
    for (int32_t i = 0; i < count && n < cap; ++i) {
        const uint32_t* s = &w[1 + i * 6];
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
        // CF-10: the state is the word's low 3 bits now; the
        // filed stamp rides above them (pre-CF-10 dockets
        // stored the bare state, which decodes identically
        // with a 0 stamp).
        c.state = (s[3] & 7u) <= 5u ? int32_t(s[3] & 7u) : 0;
        c.filedAt = s[3] >> 3;
        c.jail = int32_t(s[4] >> 16);
        c.susp = int32_t(s[4] & 0xFFFFu);
        c.publishAt = s[5]; // CFIX-SCHED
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
bool RecSeedListed(const uint32_t* seeds, int32_t n,
                   uint32_t seed) {
    for (int32_t i = 0; i < n; ++i)
        if (seeds[i] == seed) return true;
    return false;
}
// X-17b: the eviction decision, pure (see records.h). Pass 1
// never takes a record a live persona still holds; pass 2 is
// the shipped rule alone (a full store must not deadlock a
// write) and reports the forced live-held take so the caller
// can log it.
int32_t RecEvictPickIn(const RecPerson* arr, int32_t cap,
                       const uint32_t* caseSeeds,
                       int32_t nCaseSeeds,
                       const uint32_t* liveSeeds,
                       int32_t nLiveSeeds, bool& tookLiveHeld) {
    tookLiveHeld = false;
    int32_t slot = -1;
    uint32_t oldest = 0xFFFFFFFFu;
    for (int32_t i = 0; i < cap; ++i) {
        if (!arr[i].used) continue;
        if (RecSeedListed(caseSeeds, nCaseSeeds, arr[i].seed))
            continue;
        if (RecSeedListed(liveSeeds, nLiveSeeds, arr[i].seed))
            continue;
        if (arr[i].touch < oldest) {
            oldest = arr[i].touch;
            slot = i;
        }
    }
    if (slot >= 0) return slot;
    oldest = 0xFFFFFFFFu;
    for (int32_t i = 0; i < cap; ++i) {
        if (!arr[i].used) continue;
        if (RecSeedListed(caseSeeds, nCaseSeeds, arr[i].seed))
            continue;
        if (arr[i].touch < oldest) {
            oldest = arr[i].touch;
            slot = i;
        }
    }
    if (slot >= 0) tookLiveHeld = true;
    return slot;
}
// X-17a: the open vehicle card's slot defence, pure (see
// records.h).
bool CompVehSlotOk(const VehRec& vr, const char* plate) {
    return vr.used && plate[0] != '\0' && PlateEq(vr.plate, plate);
}
// Create-or-find the durable record for a seed. When the store
// is full, the least-recently-touched record with NO pending
// cases is evicted (its decided history goes with it) — except
// that a record a live persona still holds is skipped while
// any other candidate exists (X-17b); a store full of open
// cases refuses, and filings fail clean.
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
        // X-17b (extended scan, 2026-11-14): the shipped
        // eviction never checked whether a live persona still
        // holds the evicted record's seed — a long-session
        // persona could outlive his durable record, and his
        // later writes (the stop mirror above all) landed
        // nowhere. The candidate sets are censused once, the
        // decision itself is the pure RecEvictPickIn: pending
        // cases lock a record (as shipped), a live-held seed
        // skips it while any other candidate exists, and a
        // forced live-held take — every case-free record held
        // — is logged, never silent.
        uint32_t caseSeeds[kRecCaseCap];
        int32_t nCaseSeeds = 0;
        for (const auto& c : g_recCases)
            if (c.used && c.state == 0)
                caseSeeds[nCaseSeeds++] = c.seed;
        uint32_t liveSeeds[16];
        int32_t nLiveSeeds = 0;
        for (const auto& p : g_core.personas)
            if (p.used && p.ready && p.seed != 0)
                liveSeeds[nLiveSeeds++] = p.seed;
        bool tookLiveHeld = false;
        slot = RecEvictPickIn(g_recPersons, kRecPersonCap,
                              caseSeeds, nCaseSeeds, liveSeeds,
                              nLiveSeeds, tookLiveHeld);
        if (slot >= 0 && tookLiveHeld) {
            StrBuf line;
            line.Add("rec evict: live-held seed=");
            line.Num(int32_t(g_recPersons[slot].seed));
            line.Add(" (store full)");
            StopLogCp(line.buf);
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
    // Decision 2: a term that ran out while this person was
    // out of the world restores BEFORE the overlay copies the
    // licence — the live persona is born with the licence as
    // it stands now, never with a served suspension.
    RecEvaluateSuspension(slot);
    const RecPerson& r = g_recPersons[slot];
    p.license = r.license;
    p.wanted = r.wanted;
    p.timesStopped = r.timesStopped;
    p.citations = RecCitationCount(p.seed);
    g_recPersons[slot].touch = ++g_recTouchClock;
}
void RecMirrorStops(const PersonaRec& p) {
    if (!p.ready || p.seed == 0) return;
    int32_t slot = RecFind(p.seed);
    if (slot < 0) {
        // X-17c (extended scan, 2026-11-14): the shipped early
        // return dropped the count silently whenever the
        // durable record had been LRU-evicted between the stop
        // and this mirror — the live persona outlives his
        // record, and nothing said so. A write path ensures
        // (the X-4 discipline the filings below have always
        // followed): re-ensure from the live persona itself —
        // his identity is the seed, byte-stable — seeded with
        // his live licence/wanted exactly as a filing seeds a
        // fresh record, then mirror. A store that refuses
        // (wall-to-wall pending cases) logs the drop loudly;
        // silent loss is the only forbidden outcome.
        const int32_t made = RecEnsure(p.seed, p.gender);
        if (made < 0) {
            StrBuf line;
            line.Add("rec mirror: stops dropped seed=");
            line.Num(int32_t(p.seed));
            line.Add(" (store full)");
            StopLogCp(line.buf);
            return;
        }
        RecPerson& r = g_recPersons[made];
        r.license = p.license;
        r.wanted = p.wanted;
        RecPersonsSave();
        slot = made;
    }
    if (g_recPersons[slot].timesStopped == p.timesStopped) return;
    g_recPersons[slot].timesStopped = p.timesStopped;
    RecPersonsSave();
    RecSyncLog();
}
// Append a case to the docket; when full, the oldest DECIDED
// case is evicted (decided history is archival — pending cases
// are never evicted). -1 when the docket is wall-to-wall pending.
// CF-10: the court list's filed-age suffix — the filed
// stamp rendered as its age on the play clock at render
// time (" · filed just now" / " · filed 12m ago" /
// " · filed 2h 05m ago"). Unstamped cases (filed before
// CF-10) get no suffix.
template <int kCap>
void RecFiledAgeSuffix(const RecCase& c, StrBufT<kCap>& out) {
    if (!c.filedAt) return;
    const uint32_t age =
        g_playClockSec >= c.filedAt ? g_playClockSec - c.filedAt : 0;
    out.Add(" · filed ");
    if (age < 60) {
        out.Add("just now");
        return;
    }
    if (age < 3600) {
        out.Num(int32_t(age / 60));
        out.Add("m ago");
        return;
    }
    out.Num(int32_t(age / 3600));
    out.Add("h ");
    const uint32_t m = (age % 3600) / 60;
    if (m < 10) out.Add("0");
    out.Num(int32_t(m));
    out.Add("m ago");
}
// CFIX-SCHED: days from civil (Howard Hinnant's algorithm —
// exact, table-free): the number of days from 1970-01-01 to
// y-m-d in the proleptic Gregorian calendar. Pure; pinned
// in RecordsSelfTest (1970-01-01 -> 0, 2000-01-01 ->
// 10957, 2026-11-16 -> 20774).
int64_t RecDaysFromCivil(int64_t y, uint32_t m, uint32_t d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const uint32_t yoe = uint32_t(y - era * 400);
    const uint32_t doy =
        (153u * (m + (m > 2 ? -3 : 9)) + 2u) / 5u + d - 1u;
    const uint32_t doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097 + int64_t(doe) - 719468;
}
// CFIX-SCHED: the wall clock — epoch seconds (UTC) from the
// game's GET_UTC_TIME native (dev_ng commands_clock.sch:133;
// the SDK wrapper's hash matches dev_ng exactly). Probed
// before use, like every native in the tree; the broken-down
// fields are validated before any conversion, so a native
// that answers garbage reads as unavailable (0), never as a
// bogus stamp. Serves court publication ONLY (see
// records.h) — the play clock is untouched by it.
uint32_t RecWallNowSec() {
    ProbeCompNatives();
    if (!g_cn.utcTime) return 0;
    int32_t y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    CLOCK::GET_UTC_TIME(&y, &mo, &d, &h, &mi, &s);
    if (y < 2020 || y > 2100 || mo < 1 || mo > 12 || d < 1 ||
        d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 ||
        s > 61)
        return 0;
    const int64_t epoch =
        RecDaysFromCivil(y, uint32_t(mo), uint32_t(d)) * 86400 +
        int64_t(h) * 3600 + int64_t(mi) * 60 + int64_t(s);
    if (epoch <= 0 || epoch > 0xFFFFFFFFll) return 0;
    return uint32_t(epoch);
}
// CFIX-SCHED: the hearing delay authored at filing —
// LSPDFR+'s windows (CC-P4 C-5: Random.Next(2,10) minutes
// and Next(1,4) days, upper bounds exclusive): citations
// publish +2–9 minutes, charges +1–3 days. Probe-less RNG
// takes the window midpoint, CompRnd's own fail-closed
// shape.
int32_t CourtHearingDelaySec(int32_t kind) {
    if (!g_sn.randomInt)
        return kind == 0 ? 5 * 60 : 2 * 86400;
    if (kind == 0)
        return (2 + MISC::GET_RANDOM_INT_IN_RANGE(0, 8)) * 60;
    return (1 + MISC::GET_RANDOM_INT_IN_RANGE(0, 3)) * 86400;
}
// CFIX-SCHED: the court list's due suffix — the publish
// stamp rendered against the wall clock at render time
// (" · due in 7m" / " · due in 2h 05m" / " · due in 2d 4h" /
// " · due now"). Unscheduled cases (no stamp) and a missing
// wall clock show nothing.
template <int kCap>
void RecDueSuffix(const RecCase& c, StrBufT<kCap>& out) {
    if (!c.publishAt) return;
    const uint32_t wall = RecWallNowSec();
    if (!wall) return;
    out.Add(" · due ");
    if (c.publishAt <= wall) {
        out.Add("now");
        return;
    }
    const uint32_t d = c.publishAt - wall;
    out.Add("in ");
    if (d < 3600) {
        out.Num(int32_t((d + 59) / 60));
        out.Add("m");
        return;
    }
    if (d < 86400) {
        out.Num(int32_t(d / 3600));
        out.Add("h ");
        const uint32_t m = (d % 3600) / 60;
        if (m < 10) out.Add("0");
        out.Num(int32_t(m));
        out.Add("m");
        return;
    }
    out.Num(int32_t(d / 86400));
    out.Add("d ");
    out.Num(int32_t((d % 86400) / 3600));
    out.Add("h");
}
// CF-4 (custody audit CC-F4): the pending-twin scan — a
// PENDING (state 0) case with the same (seed, kind, idx).
// While the first filing is unprocessed, a second identical
// filing is mechanically the same act (RecCase carries no
// clock to tell two incidents apart); once decided, a later
// identical charge is a new incident and files normally.
// Returns the twin's slot, or -1.
int32_t RecCaseFindPending(uint32_t seed, int32_t kind,
                           int32_t idx) {
    for (int32_t i = 0; i < kRecCaseCap; ++i) {
        const RecCase& c = g_recCases[i];
        if (c.used && c.state == 0 && c.seed == seed &&
            c.kind == kind && c.idx == idx)
            return i;
    }
    return -1;
}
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
    // CF-10: the filed stamp — every filing in the tree
    // passes this funnel, so every case carries its filing
    // moment on the play clock.
    c.filedAt = g_playClockSec;
    // CFIX-SCHED: the publication stamp, authored HERE, at
    // filing — an absolute wall-clock time (filing moment +
    // the kind's hearing window). 0 when wall time is
    // unavailable; the publish poll stamps it later if the
    // clock appears (and the court press can always force
    // the hearing meanwhile).
    {
        const uint32_t wall = RecWallNowSec();
        c.publishAt =
            wall ? wall + uint32_t(CourtHearingDelaySec(kind))
                 : 0;
    }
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
    // CF-4: a pending twin means this act is already on file
    // — append nothing, push no event, and report success
    // (the case IS on file; the pickers name the truth to
    // the officer — see the kClCiteItems row). Duplicates
    // otherwise persist, get processed, and inflate priors:
    // RecPriorCountIn counts every decided case, and priors
    // drive both the conviction roll and the sentence
    // multiplier — two filings of one act manufacture
    // criminal history. (PC has no dedupe either, but its
    // delete-by-identifier bug makes its duplicates drop
    // each other; matching PC's shape would import the bug
    // without its accidental brake.)
    if (RecCaseFindPending(seed, 0, citIdx) >= 0) return true;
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
    // CF-4: pending-twin dedupe, as in RecFileCitation. (The
    // CF-3 deferred count below is not skipped by this early
    // return in any reachable sequence: the filing that
    // created the twin already ran it, and a booking that
    // could stamp the marker requires CustodyHasCharge to
    // read false — impossible while a kind-1 twin stands.)
    if (RecCaseFindPending(seed, 1, chargeIdx) >= 0) return true;
    if (RecCaseAdd(seed, 1, chargeIdx, kClCharges[chargeIdx].fine) < 0)
        return false;
    // CF-3 (custody audit CC-F3): the deferred arrest count.
    // A charges-less booking stamped bookedUncounted on the
    // record (CustodyBookRecord); this landed charge filing
    // is the moment the count comes due — perform it (same
    // 255 cap as the booking's own increment), clear the
    // marker, save. Exactly once per marker: the clear rides
    // the same write. Citations never trigger it
    // (CustodyHasCharge's own rule: kind 1 only).
    {
        const int32_t slot = RecFind(seed);
        if (slot >= 0 && g_recPersons[slot].bookedUncounted) {
            if (g_recPersons[slot].arrests < 255)
                ++g_recPersons[slot].arrests;
            g_recPersons[slot].bookedUncounted = 0;
            RecPersonsSave();
        }
    }
    PushEvent(LxApi::EV_CHARGE_FILED, chargeIdx, int32_t(seed));
    RecCasesSave();
    RecSyncLog();
    return true;
}

// ---------- court -------------------------------------------------------------
// Processing resolves a case from its own data. Citations are
// upheld (the fine stands, prior-scaled). Charges roll a
// verdict — 85% guilty at the anchor, raised by the person's
// priors (Decision 3; v1 choice; without the RNG probe the
// court reads the case as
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
    int32_t priors = 0;  // Decision 3: priors weighed in this
                         // verdict (0 = the shipped flat form)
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
// ---------- licence-consequence expiry + court memory -----------------------
// Decision 2's evaluation (pure decision first): a suspension
// or revocation is a term in played time — licence 4 or 5 with
// months on record and a stamped expiry at or before now has
// been SERVED, and the licence reads as its pre-consequence
// standing again.
bool RecSuspExpiredAt(const RecPerson& r, uint32_t nowSec) {
    return (r.license == 4 || r.license == 5) &&
           r.suspMonths > 0 && r.suspExpirySec != 0 &&
           nowSec >= r.suspExpirySec;
}
int32_t RecSuspRestoredLicense(const RecPerson& r) {
    // The captured standing; a corrupt or self-referential
    // value (a suspension restoring to a suspension) falls
    // back to Valid.
    return (r.suspPrev >= 0 && r.suspPrev <= 3) ? r.suspPrev : 3;
}
bool RecSuspEvaluate(RecPerson& r, uint32_t nowSec) {
    if (r.license != 4 && r.license != 5) return false;
    if (r.suspMonths <= 0) return false;
    if (r.suspExpirySec == 0) {
        // Unstamped term (a pre-B7 record, or one carried by
        // the ALPR migration before B7): the term starts at
        // its first evaluation, full length — the clock only
        // exists from this build on. The restoration state is
        // the legacy default (Valid): the record carries no
        // earlier standing.
        r.suspPrev = 3;
        r.suspExpirySec =
            nowSec + uint32_t(r.suspMonths) * kSuspMonthPlaySec;
        return true;
    }
    if (!RecSuspExpiredAt(r, nowSec)) return false;
    r.license = RecSuspRestoredLicense(r);
    r.suspMonths = 0;
    r.suspExpirySec = 0;
    r.suspPrev = 0;
    return true;
}
bool RecEvaluateSuspension(int32_t slot) {
    if (slot < 0 || slot >= kRecPersonCap) return false;
    RecPerson& r = g_recPersons[slot];
    if (!r.used) return false;
    const int32_t before = r.license;
    if (!RecSuspEvaluate(r, g_playClockSec)) return false;
    RecPersonsSave();
    RecSyncLog();
    // A restoration reaches the live persona too (the verdict
    // writer's pattern: durable and live move together). A
    // lazy stamp changes nothing the live side can see.
    if (r.license != before)
        if (PersonaRec* live = RecLivePersona(r.seed)) {
            live->license = r.license;
            g_core.dirty = true;
        }
    return true;
}
// Decision 3's prior census (pure): the person's decided-
// against cases — citations upheld (state 1), charges guilty
// (states 3/4/5). The case being processed is still pending
// (state 0) when its verdict rolls, so it never counts
// itself; dismissed (2) and pending (0) never count.
int32_t RecPriorCountIn(const RecCase* arr, int32_t cap,
                        uint32_t seed) {
    if (seed == 0) return 0;
    int32_t n = 0;
    for (int32_t i = 0; i < cap; ++i) {
        const RecCase& c = arr[i];
        if (!c.used || c.seed != seed) continue;
        if (c.state == 1 || c.state == 3 || c.state == 4 ||
            c.state == 5)
            ++n;
    }
    return n;
}
// Decision 1's census (pure): the person's charge cases on
// file, any state — the docket's kind 1. Citations (kind 0)
// are the traffic-ticket track and never qualify a booking.
int32_t RecChargeCaseCountIn(const RecCase* arr, int32_t cap,
                             uint32_t seed) {
    if (seed == 0) return 0;
    int32_t n = 0;
    for (int32_t i = 0; i < cap; ++i)
        if (arr[i].used && arr[i].seed == seed && arr[i].kind == 1)
            ++n;
    return n;
}
// Decision 3's curves (his picks, as amended): the shipped
// anchors are the floor — a first offender (0 priors) keeps
// the flat 85% conviction exactly, and the citation uphold
// anchor is already 100%, so priors express there only
// through the punishment multiplier. Each prior adds 3
// conviction points (cap 98 — the court can always still
// acquit) and 10% punishment (cap x2.00), applied at verdict
// time to the rolled fine, jail term and licence term; the
// tables' own base values never change.
int32_t CourtConvictPct(int32_t priors) {
    if (priors < 0) priors = 0;
    const int32_t pct = kCourtGuiltyPct + 3 * priors;
    return pct > 98 ? 98 : pct;
}
int32_t CourtPunishMultPct(int32_t priors) {
    if (priors < 0) priors = 0;
    const int32_t m = 100 + 10 * priors;
    return m > 200 ? 200 : m;
}
// One consequence landing on a record (Decision 2's stacking
// rule, the shipped overwrite semantics extended): the new
// term REPLACES the running one — length and expiry restart
// from this verdict — while the restoration standing is
// preserved from before the FIRST active consequence, so a
// second verdict mid-term cannot make the suspension restore
// to "Suspended".
void RecImposeLicenceConsequence(RecPerson& r, int32_t lic,
                                 int32_t months,
                                 uint32_t nowSec) {
    if (!((r.license == 4 || r.license == 5) && r.suspMonths > 0))
        r.suspPrev = r.license;
    r.license = lic;
    r.suspMonths = months;
    r.suspExpirySec =
        months > 0 ? nowSec + uint32_t(months) * kSuspMonthPlaySec
                   : 0;
}

bool RecProcessCase(int32_t slot, CourtResult& out) {
    if (slot < 0 || slot >= kRecCaseCap) return false;
    RecCase& c = g_recCases[slot];
    if (!c.used || c.state != 0) return false;
    out = CourtResult{};
    out.ok = true;
    // Court memory (Decision 3, as amended): the person's
    // prior decided-against cases weigh on this verdict —
    // the conviction roll and every punishment magnitude —
    // while a first offender (0 priors) gets the shipped flat
    // form exactly (85% / x1.00; the citation anchor is 100%
    // already, so priors move only its fine).
    const int32_t priors =
        RecPriorCountIn(g_recCases, kRecCaseCap, c.seed);
    out.priors = priors;
    const int32_t mult = CourtPunishMultPct(priors);
    if (c.kind == 0) {
        c.state = 1; // citation upheld — the fine stands,
                     // scaled by the prior weight
        out.code = 0;
        out.fine = (c.fine * mult) / 100;
        c.fine = out.fine;
    } else {
        const ClChargeDef& ch = kClCharges[c.idx];
        if (!CompRndPct(CourtConvictPct(priors))) {
            c.state = 2; // dismissed
            c.fine = 0;
            out.code = 1;
        } else {
            out.fine = (ch.fine * CompRnd(25, 100)) / 100;
            out.fine = (out.fine * mult) / 100;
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
                if (c.jail > 0) c.jail = (c.jail * mult) / 100;
                out.jail = c.jail;
                if (c.jail > 0) { c.state = 5; out.code = 4; }
                else { c.state = 3; out.code = 2; }
            }
            // Traffic charges: the license pays too — as a
            // TERM in played time now (Decision 2): both the
            // suspension and the revocation carry the charge's
            // rolled term (prior-scaled), stamped against the
            // play clock by RecImposeLicenceConsequence; at
            // expiry the licence restores to its standing
            // before the consequence.
            if (ch.suspChance >= 0) {
                const int32_t pslot = RecFind(c.seed);
                if (CompRndPct(ch.revokeChance)) {
                    out.revoked = true;
                    out.susp =
                        (CompRnd(ch.suspMin, ch.suspMax) * mult) /
                        100;
                    c.susp = out.susp;
                    if (pslot >= 0)
                        RecImposeLicenceConsequence(
                            g_recPersons[pslot], 5, out.susp,
                            g_playClockSec);
                    if (PersonaRec* live = RecLivePersona(c.seed)) {
                        live->license = 5;
                        g_core.dirty = true;
                    }
                } else if (CompRndPct(ch.suspChance)) {
                    out.susp =
                        (CompRnd(ch.suspMin, ch.suspMax) * mult) /
                        100;
                    c.susp = out.susp;
                    if (pslot >= 0)
                        RecImposeLicenceConsequence(
                            g_recPersons[pslot], 4, out.susp,
                            g_playClockSec);
                    if (PersonaRec* live = RecLivePersona(c.seed)) {
                        live->license = 4;
                        g_core.dirty = true;
                    }
                }
                RecPersonsSave();
            }
        }
    }
    {
        StrBuf line;
        line.Add("court: verdict seed=");
        line.Num(int32_t(c.seed));
        line.Add(" priors=");
        line.Num(priors);
        line.Add(" code=");
        line.Num(out.code);
        StopLogCp(line.buf);
    }
    PushEvent(LxApi::EV_COURT, out.code, int32_t(c.seed));
    RecCasesSave();
    RecSyncLog();
    return true;
}
// CFIX-SCHED: the publication poll (his ruling 2026-11-16:
// adopt PC scheduling; LSPDFR+'s CourtSystemMainLogic is
// the shape, cc2 C-12). Once per accumulated play second:
// every pending case whose absolute publish stamp has come
// up is processed by the same adjudicator the court press
// uses — the verdict roll happens at publication, as on PC,
// with priors counted at that moment (RecProcessCase reads
// them live). Because the stamp is an absolute wall-clock
// time in the durable record, a case whose time came up
// while the game was closed is simply due at the first poll
// after boot — closing the game neither loses nor stalls a
// verdict. Unscheduled pending cases (filed while wall time
// was unavailable) are stamped when the clock appears. At
// most 8 cases publish per poll: a long absence can make
// dozens due at once, and each publication saves the
// docket — the cap spreads a boot backlog over a few
// seconds of play instead of one frame (any specific case
// can still be forced at the court press). The verdict
// surfaces as a feed line: the case's own line when one
// publishes, a count when several do (the decided cases
// themselves live on the person cards and the docket).
void CourtPublishPoll() {
    const uint32_t wall = RecWallNowSec();
    if (!wall) return;
    int32_t published = 0;
    bool stamped = false;
    StrBuf one;
    for (int32_t i = 0; i < kRecCaseCap; ++i) {
        RecCase& c = g_recCases[i];
        if (!c.used || c.state != 0) continue;
        if (!c.publishAt) {
            c.publishAt =
                wall + uint32_t(CourtHearingDelaySec(c.kind));
            stamped = true;
            continue;
        }
        if (c.publishAt > wall) continue;
        if (published >= 8) continue;
        const RecCase before = c;
        CourtResult r;
        if (!RecProcessCase(i, r)) continue;
        ++published;
        if (published == 1) {
            const int32_t pslot = RecFind(before.seed);
            StrBuf name;
            RecPersonName(
                before.seed,
                pslot >= 0 ? g_recPersons[pslot].gender : 0,
                name);
            one.Add("Court: ");
            one.Add(name.buf);
            one.Add(" — ");
            one.Add(before.kind == 0
                        ? kClCitations[before.idx].name
                        : kClCharges[before.idx].name);
            one.Add(before.kind == 0
                        ? ": citation upheld"
                        : (r.code == 1 ? ": NOT GUILTY"
                                       : ": GUILTY"));
        }
    }
    if (stamped) RecCasesSave();
    if (published == 1) {
        Notify(one.buf);
    } else if (published > 1) {
        StrBuf m;
        m.Add("Court: ");
        m.Num(published);
        m.Add(" verdicts published");
        Notify(m.buf);
    }
}
// ---------- G-D1 owner binding: the pure decisions ---------------------------
// The two decisions inside the driver-is-the-owner binding,
// kept pure (plain structs in, plain structs out — no stores,
// no natives) so the boot battery can pin them inside
// RecordsSelfTest below. The live binding that applies them
// (VehRecBindSlotPersona) sits with the vehicle records.
// Apply a driver binding to a vehicle record: a stolen record
// keeps the plate-hash stranger (owner != driver IS the stolen
// tell), a borrowed record keeps him too (he IS the true
// owner — the driver really is just borrowing the car), a
// bound record never rebinds to a later driver, and a
// seedless driver binds nothing. True when the record changed.
bool VehRecApplyDriverOwner(VehRec& r, uint32_t driverSeed) {
    if (r.stolen || r.borrowed || r.ownerDriverBound ||
        driverSeed == 0)
        return false;
    const bool changed = r.ownerSeed != driverSeed;
    r.ownerSeed = driverSeed;
    r.ownerDriverBound = true;
    return changed;
}
// Transfer the ALPR-stamped state off the old owner record
// onto the driver's: the flag names WHICH state was stamped —
// flag 6 stamped wanted; flags 7-10 stamped the licence (with
// its suspension months when the state is Suspended, cleared
// otherwise). The unstamped field is never touched: the old
// record's other field is a RecEnsure default, not evidence.
// True when the driver's record changed.
bool VehOwnerApplyAlprState(RecPerson& to, const RecPerson& from,
                            int32_t alprFlag) {
    if (alprFlag == 6) {
        if (to.wanted == from.wanted) return false;
        to.wanted = from.wanted;
        return true;
    }
    if (alprFlag >= 7 && alprFlag <= 10) {
        const int32_t susp = from.license == 4 ? from.suspMonths : 0;
        if (to.license == from.license && to.suspMonths == susp)
            return false;
        to.license = from.license;
        to.suspMonths = susp;
        // Decision 2: the licence's term travels with it — the
        // stamped expiry and the restoration standing move to
        // the bound record whole, so the migrated suspension
        // ends on its own clock, not a fresh lazy stamp.
        to.suspPrev = from.suspPrev;
        to.suspExpirySec = from.license == 4 ? from.suspExpirySec : 0;
        return true;
    }
    return false;
}
// The store roundtrip check (self-test stage 3): synthetic
// records through the same pack/unpack pair the stores use —
// pure buffer work, the live stores are never touched.
bool RecordsSelfTest() {
    if (kRecPersonCap != 360 || kRecCaseCap != 432) return false;
    // CFIX-SCHED: the civil-date conversion the wall clock
    // stands on, pinned against known epochs.
    if (RecDaysFromCivil(1970, 1, 1) != 0 ||
        RecDaysFromCivil(2000, 1, 1) != 10957 ||
        RecDaysFromCivil(2026, 11, 16) != 20774)
        return false;
    RecPerson pin[3];
    pin[0].used = true; pin[0].seed = 123456u; pin[0].gender = 1;
    pin[0].wanted = 1; pin[0].license = 5; pin[0].suspMonths = 7;
    pin[0].suspPrev = 2; pin[0].suspExpirySec = 123456u;
    pin[0].timesStopped = 9; pin[0].touch = 42; pin[0].arrests = 3;
    pin[1].used = true; pin[1].seed = 77u; pin[1].gender = 0;
    pin[1].wanted = 0; pin[1].license = 4; pin[1].suspMonths = 24;
    pin[1].suspPrev = 3; pin[1].suspExpirySec = 999999u;
    pin[1].timesStopped = 1; pin[1].touch = 43; pin[1].arrests = 0;
    pin[2].used = true; pin[2].seed = 999999u; pin[2].license = 3;
    uint32_t (&w)[kRecPersonWords] = g_recStoreWords;
    uint32_t (&wc)[kRecCaseWords] = g_recCaseStoreWords;
    RecPersonsPack(pin, 3, w);
    static RecPerson pout[kRecPersonCap];
    const int32_t pn = RecPersonsUnpack(w, pout, kRecPersonCap);
    if (pn != 3) return false;
    for (int32_t i = 0; i < 3; ++i) {
        if (pout[i].seed != pin[i].seed ||
            pout[i].gender != pin[i].gender ||
            pout[i].wanted != pin[i].wanted ||
            pout[i].license != pin[i].license ||
            pout[i].suspMonths != pin[i].suspMonths ||
            pout[i].suspPrev != pin[i].suspPrev ||
            pout[i].suspExpirySec != pin[i].suspExpirySec ||
            pout[i].timesStopped != pin[i].timesStopped ||
            pout[i].arrests != pin[i].arrests ||
            pout[i].touch != pin[i].touch)
            return false;
    }
    RecCase cin[3];
    cin[0].used = true; cin[0].seed = 123456u; cin[0].kind = 0;
    cin[0].idx = 45; cin[0].fine = 1500; cin[0].state = 0;
    cin[0].filedAt = 12345u; cin[0].publishAt = 1794830400u;
    cin[1].used = true; cin[1].seed = 77u; cin[1].kind = 1;
    cin[1].idx = 254; cin[1].fine = 10000; cin[1].state = 5;
    cin[1].jail = kRecLifeJail; cin[1].susp = 12;
    cin[1].filedAt = 999u; cin[1].publishAt = 1795000000u;
    cin[2].used = true; cin[2].seed = 999999u; cin[2].kind = 1;
    cin[2].idx = 0; cin[2].fine = 250; cin[2].state = 4;
    RecCasesPack(cin, 3, wc);
    static RecCase cout[kRecCaseCap];
    const int32_t cn = RecCasesUnpack(wc, cout, kRecCaseCap);
    if (cn != 3) return false;
    for (int32_t i = 0; i < 3; ++i) {
        if (cout[i].seed != cin[i].seed ||
            cout[i].kind != cin[i].kind ||
            cout[i].idx != cin[i].idx ||
            cout[i].fine != cin[i].fine ||
            cout[i].state != cin[i].state ||
            cout[i].jail != cin[i].jail ||
            cout[i].susp != cin[i].susp ||
            cout[i].filedAt != cin[i].filedAt ||
            cout[i].publishAt != cin[i].publishAt)
            return false;
    }
    // G-D1 owner binding, the pure decisions: a normal record
    // binds to its driver and then never rebinds to a second
    // driver; a stolen record keeps the plate stranger, and a
    // borrowed record keeps him too (he is the true owner);
    // the ALPR migration moves exactly the stamped field
    // (wanted for flag 6, the licence — with its suspension
    // months — for flags 7-10) and leaves the other field
    // alone.
    {
        VehRec vr;
        vr.used = true;
        vr.ownerSeed = 424242u;
        if (!VehRecApplyDriverOwner(vr, 777u)) return false;
        if (vr.ownerSeed != 777u || !vr.ownerDriverBound)
            return false;
        if (VehRecApplyDriverOwner(vr, 888u)) return false;
        if (vr.ownerSeed != 777u) return false;
        VehRec vs;
        vs.used = true;
        vs.ownerSeed = 424242u;
        vs.stolen = true;
        if (VehRecApplyDriverOwner(vs, 777u)) return false;
        if (vs.ownerSeed != 424242u || vs.ownerDriverBound)
            return false;
        VehRec vb;
        vb.used = true;
        vb.ownerSeed = 424242u;
        vb.borrowed = true;
        if (VehRecApplyDriverOwner(vb, 777u)) return false;
        if (vb.ownerSeed != 424242u || vb.ownerDriverBound)
            return false;
        RecPerson drv, own;
        drv.wanted = 0; drv.license = 3; drv.suspMonths = 0;
        own.wanted = 1; own.license = 3; own.suspMonths = 0;
        if (!VehOwnerApplyAlprState(drv, own, 6)) return false;
        if (drv.wanted != 1 || drv.license != 3) return false;
        RecPerson drv2, own2;
        drv2.wanted = 1; drv2.license = 3; drv2.suspMonths = 0;
        own2.wanted = 0; own2.license = 4; own2.suspMonths = 12;
        if (!VehOwnerApplyAlprState(drv2, own2, 9)) return false;
        if (drv2.license != 4 || drv2.suspMonths != 12 ||
            drv2.wanted != 1)
            return false;
        RecPerson drv3, own3;
        drv3.wanted = 0; drv3.license = 3;
        own3.wanted = 0; own3.license = 1;
        if (!VehOwnerApplyAlprState(drv3, own3, 7)) return false;
        if (drv3.license != 1 || drv3.wanted != 0) return false;
        if (VehOwnerApplyAlprState(drv3, own3, 5)) return false;
    }
    // G-D2 (2026-11-14): the seed mix is deterministic, and
    // the counter term separates peds of the same model first
    // seen at the same spot — the car-occupants case that
    // used to merge identities. Model and position terms
    // separate too, and the mix never yields the no-persona
    // seed 0 (the all-zero corner included).
    {
        const uint32_t pm = PersonaSeedMix(4242u, 0x12345678u, 7u);
        if (pm == 0) return false;
        if (PersonaSeedMix(4242u, 0x12345678u, 7u) != pm)
            return false;
        if (PersonaSeedMix(4242u, 0x12345678u, 8u) == pm)
            return false;
        if (PersonaSeedMix(4242u, 0x87654321u, 7u) == pm)
            return false;
        if (PersonaSeedMix(4243u, 0x12345678u, 7u) == pm)
            return false;
        if (PersonaSeedMix(0u, 0u, 0u) == 0) return false;
        uint32_t seen[32];
        for (uint32_t c = 0; c < 32u; ++c) {
            seen[c] = PersonaSeedMix(9000u, 0x0BADF00Du, c + 1u);
            if (seen[c] == 0) return false;
            for (uint32_t j = 0; j < c; ++j)
                if (seen[c] == seen[j]) return false;
        }
    }
    // G-D4 (2026-11-14): the plate + model scan — same plate
    // and same model is the same car; same plate, different
    // model is a different car (no match, so VehRecSlotFor
    // creates its own record); a stored model of 0 completes
    // against any model; a query model of 0 is the plate-only
    // question; unused records never match.
    {
        VehRec va[4];
        for (int32_t i = 0; i < 4; ++i) va[i] = VehRec{};
        auto setPlate = [](VehRec& r, const char* p) {
            int32_t i = 0;
            while (p[i] && i < 15) { r.plate[i] = p[i]; ++i; }
            r.plate[i] = '\0';
        };
        va[0].used = true; setPlate(va[0], "AAA 111");
        va[0].model = 1111u; va[0].ownerSeed = 111u;
        va[1].used = true; setPlate(va[1], "AAA 111");
        va[1].model = 2222u; va[1].ownerSeed = 222u;
        va[2].used = true; setPlate(va[2], "BBB 222");
        va[2].model = 0u;
        setPlate(va[3], "AAA 111"); va[3].model = 3333u; // unused
        if (VehRecFindIn(va, 4, "AAA 111", 1111u) != 0)
            return false;
        if (VehRecFindIn(va, 4, "AAA 111", 2222u) != 1)
            return false;
        if (VehRecFindIn(va, 4, "AAA 111", 3333u) != -1)
            return false;
        if (VehRecFindIn(va, 4, "AAA 111", 0u) != 0)
            return false;
        if (VehRecFindIn(va, 4, "BBB 222", 9999u) != 2)
            return false;
        if (VehRecFindIn(va, 4, "CCC 333", 1u) != -1)
            return false;
    }
    // X-6 (extended scan, 2026-11-14): the contraband
    // derivation — deterministic, seed 0 carries nothing,
    // values stay inside the two category bits, and the rate
    // over a raw seed sweep sits in a loose band around the
    // carry class's 1-in-8 (the mixed seeds generation feeds
    // it are ~uniform, like this sweep).
    {
        if (PersonaSeedContraband(0u) != 0) return false;
        int32_t carriers = 0;
        for (uint32_t sd = 1; sd <= 800u; ++sd) {
            const uint32_t cb = PersonaSeedContraband(sd);
            if (cb & ~3u) return false;
            if (PersonaSeedContraband(sd) != cb) return false;
            if (cb) ++carriers;
        }
        if (carriers < 60 || carriers > 140) return false;
    }
    // X-1 (extended scan, 2026-11-14): the impairment
    // derivation's bracket edges — sober below 70, the
    // under band 3..7 across [70,85), the over band 8..15
    // from 85, and the drug draw's 20% edge.
    {
        int32_t bac = -1, drugs = -1;
        PersonaImpairFromRolls(69, 7, 4, 0, bac, drugs);
        if (bac != 0 || drugs != 1) return false;
        PersonaImpairFromRolls(70, 7, 0, 19, bac, drugs);
        if (bac != 3 || drugs != 1) return false;
        PersonaImpairFromRolls(84, 7, 4, 20, bac, drugs);
        if (bac != 7 || drugs != 0) return false;
        PersonaImpairFromRolls(85, 0, 4, 99, bac, drugs);
        if (bac != 8 || drugs != 0) return false;
        PersonaImpairFromRolls(99, 7, 4, 0, bac, drugs);
        if (bac != 15 || drugs != 1) return false;
        PersonaImpairFromRolls(0, 0, 0, 20, bac, drugs);
        if (bac != 0 || drugs != 0) return false;
    }
    // Fail-to-provide gate (Traffic Policer's ini 15%): the
    // draw's edge sits exactly at 15.
    {
        if (!PersonaImpairRefuses(0)) return false;
        if (!PersonaImpairRefuses(14)) return false;
        if (PersonaImpairRefuses(15)) return false;
        if (PersonaImpairRefuses(99)) return false;
    }
    // X-14 (callouts B-2): the Open Carry trait gate — the
    // pair the callout verb reads. Seed 5: carries (5 % 8)
    // and licensed (5 % 11 != 0). Seed 77: carries
    // (77 % 8 == 5) and UNLICENSED (77 % 11 == 0 — the
    // wanted residue; the records-hit population). Seed 6:
    // no carry trait at all. Seed 0: no persona, no traits.
    {
        if (!PersonaSeedCarries(5u)) return false;
        if (!PersonaSeedFirearmLicensed(5u)) return false;
        if (!PersonaSeedCarries(77u)) return false;
        if (PersonaSeedFirearmLicensed(77u)) return false;
        if (PersonaSeedCarries(6u)) return false;
        if (PersonaSeedFirearmLicensed(6u)) return false;
        if (PersonaSeedCarries(0u)) return false;
        if (PersonaSeedFirearmLicensed(0u)) return false;
    }
    // X-17b (extended scan, 2026-11-14): the eviction
    // decision — a case-locked record is never taken, a
    // live-held record is skipped while any other candidate
    // exists, the forced take (every case-free record
    // live-held) still lands on the least-recently-touched
    // case-free record and flags itself, and a wall of
    // pending cases refuses outright. Ties keep array order.
    {
        RecPerson ea[4];
        for (int32_t i = 0; i < 4; ++i) ea[i] = RecPerson{};
        ea[0].used = true; ea[0].seed = 101u; ea[0].touch = 5;
        ea[1].used = true; ea[1].seed = 102u; ea[1].touch = 3;
        ea[2].used = true; ea[2].seed = 103u; ea[2].touch = 1;
        ea[3].used = true; ea[3].seed = 104u; ea[3].touch = 3;
        const uint32_t caseSeeds[1] = {102u};
        const uint32_t liveSeeds[1] = {103u};
        bool forced = true;
        // 103 is the true LRU but live-held, 102 ties next
        // but is case-locked: the pick falls to 104 (touch 3,
        // ahead of 101's 5) — neither defence is decorative.
        if (RecEvictPickIn(ea, 4, caseSeeds, 1, liveSeeds, 1,
                           forced) != 3)
            return false;
        if (forced) return false;
        const uint32_t liveAll[3] = {101u, 103u, 104u};
        // Every case-free record live-held: the forced take
        // lands on the case-free LRU (103, touch 1) and flags
        // itself.
        if (RecEvictPickIn(ea, 4, caseSeeds, 1, liveAll, 3,
                           forced) != 2)
            return false;
        if (!forced) return false;
        const uint32_t caseAll[4] = {101u, 102u, 103u, 104u};
        if (RecEvictPickIn(ea, 4, caseAll, 4, liveSeeds, 1,
                           forced) != -1)
            return false;
        // Tie-break: 103 locked away, 102 and 104 tie at
        // touch 3 — the first in array order wins (the
        // shipped strict-< discipline).
        const uint32_t case103[1] = {103u};
        if (RecEvictPickIn(ea, 4, case103, 1, liveSeeds, 0,
                           forced) != 1)
            return false;
        if (forced) return false;
    }
    // X-17a (extended scan, 2026-11-14): the open vehicle
    // card's slot defence — the record under the cached slot
    // is the card's car only while used and still carrying
    // the plate the card opened on; a recycled slot (another
    // plate) and an empty selection both refuse.
    {
        VehRec cv;
        cv.used = true;
        int32_t i = 0;
        const char* cp = "AAA 111";
        while (cp[i] && i < 15) { cv.plate[i] = cp[i]; ++i; }
        cv.plate[i] = '\0';
        if (!CompVehSlotOk(cv, "AAA 111")) return false;
        if (CompVehSlotOk(cv, "BBB 222")) return false;
        if (CompVehSlotOk(cv, "")) return false;
        cv.used = false;
        if (CompVehSlotOk(cv, "AAA 111")) return false;
    }
    // RECCAP (2026-11-16): the widened store at full
    // capacity — every person slot and every case slot
    // roundtrips (persons slot 42 straddles the first chunk
    // boundary at word 256, case slot 51 likewise, and the
    // last slots sit in the final chunk), and the seal
    // refuses a tampered payload whole: a flipped word or a
    // missing marker decodes as an empty store, never a
    // misread. A pre-RECCAP payload carries no v3 marker,
    // so the marker refusal is also the old-format
    // rejection at this layer (the store layer never opens
    // the old files at all — his save wipe, 2026-11-16).
    {
        static RecPerson big[kRecPersonCap];
        static RecPerson bigOut[kRecPersonCap];
        for (int32_t i = 0; i < kRecPersonCap; ++i) {
            big[i] = RecPerson{};
            big[i].used = true;
            big[i].seed = uint32_t(1000 + i);
            big[i].gender = i & 1;
            big[i].license = 3;
            big[i].timesStopped = i;
            big[i].touch = uint32_t(i + 1);
        }
        RecPersonsPack(big, kRecPersonCap, w);
        if (RecPersonsUnpack(w, bigOut, kRecPersonCap) !=
            kRecPersonCap)
            return false;
        if (bigOut[0].seed != 1000u ||
            bigOut[42].seed != 1042u ||
            bigOut[42].timesStopped != 42 ||
            bigOut[kRecPersonCap - 1].seed !=
                uint32_t(1000 + kRecPersonCap - 1) ||
            bigOut[kRecPersonCap - 1].touch !=
                uint32_t(kRecPersonCap))
            return false;
        w[100] ^= 0xFFu; // tamper: the CRC seal refuses it
        if (RecPersonsUnpack(w, bigOut, kRecPersonCap) != 0)
            return false;
        RecPersonsPack(big, kRecPersonCap, w);
        w[kRecPersonWords - 3] = 0; // marker gone: refused
        if (RecPersonsUnpack(w, bigOut, kRecPersonCap) != 0)
            return false;
        static RecCase cbig[kRecCaseCap];
        static RecCase cbigOut[kRecCaseCap];
        for (int32_t i = 0; i < kRecCaseCap; ++i) {
            cbig[i] = RecCase{};
            cbig[i].used = true;
            cbig[i].seed = uint32_t(2000 + i);
            cbig[i].kind = i & 1;
            cbig[i].idx = 1;
            cbig[i].fine = 100 + i;
            cbig[i].state = 0;
            cbig[i].filedAt = uint32_t(i);
            cbig[i].publishAt = 1800000000u + uint32_t(i);
        }
        RecCasesPack(cbig, kRecCaseCap, wc);
        if (RecCasesUnpack(wc, cbigOut, kRecCaseCap) !=
            kRecCaseCap)
            return false;
        if (cbigOut[51].seed != 2051u ||
            cbigOut[kRecCaseCap - 1].fine !=
                100 + kRecCaseCap - 1)
            return false;
        // CFIX-SCHED: the publish stamp roundtrips at the
        // chunk-boundary slots and the cap slot alike.
        if (cbigOut[51].publishAt != 1800000051u ||
            cbigOut[kRecCaseCap - 1].publishAt !=
                1800000000u + uint32_t(kRecCaseCap - 1) ||
            cbigOut[51].filedAt != 51u)
            return false;
        wc[7] ^= 1u; // tamper: the CRC seal refuses it
        if (RecCasesUnpack(wc, cbigOut, kRecCaseCap) != 0)
            return false;
    }
    // B7 — Decision 2's evaluation: a stamped term restores
    // at its expiry second (not before) to the captured
    // standing; an unstamped term is stamped at first
    // evaluation with the legacy default standing; inert
    // shapes (no suspension state, no months) never change.
    {
        RecPerson r;
        r.used = true; r.seed = 42u; r.license = 4;
        r.suspMonths = 12; r.suspPrev = 2;
        r.suspExpirySec = 7200u;
        if (RecSuspExpiredAt(r, 7199u)) return false;
        if (!RecSuspExpiredAt(r, 7200u)) return false;
        if (RecSuspEvaluate(r, 7199u)) return false;
        if (r.license != 4 || r.suspMonths != 12) return false;
        if (!RecSuspEvaluate(r, 7200u)) return false;
        if (r.license != 2 || r.suspMonths != 0 ||
            r.suspExpirySec != 0)
            return false;
        RecPerson u;
        u.used = true; u.seed = 43u; u.license = 5;
        u.suspMonths = 24; u.suspPrev = 0; u.suspExpirySec = 0;
        if (!RecSuspEvaluate(u, 1000u)) return false;
        if (u.license != 5 || u.suspPrev != 3 ||
            u.suspExpirySec != 1000u + 24u * kSuspMonthPlaySec)
            return false;
        if (!RecSuspEvaluate(u, 1000u + 24u * kSuspMonthPlaySec))
            return false;
        if (u.license != 3 || u.suspMonths != 0) return false;
        RecPerson inert;
        inert.used = true; inert.seed = 44u; inert.license = 3;
        inert.suspMonths = 12; inert.suspExpirySec = 1u;
        if (RecSuspEvaluate(inert, 999999u)) return false;
        RecPerson nomonths;
        nomonths.used = true; nomonths.seed = 45u;
        nomonths.license = 4; nomonths.suspMonths = 0;
        nomonths.suspExpirySec = 1u;
        if (RecSuspEvaluate(nomonths, 999999u)) return false;
        // Stacking: a second consequence mid-term replaces
        // the term but keeps the first standing.
        RecPerson st;
        st.used = true; st.seed = 46u; st.license = 3;
        RecImposeLicenceConsequence(st, 4, 12, 0u);
        if (st.suspPrev != 3 || st.suspExpirySec != 7200u)
            return false;
        RecImposeLicenceConsequence(st, 5, 24, 100u);
        if (st.license != 5 || st.suspPrev != 3 ||
            st.suspExpirySec != 100u + 14400u)
            return false;
        if (!RecSuspEvaluate(st, 100u + 14400u)) return false;
        if (st.license != 3) return false;
    }
    // B7 — Decisions 1 + 3 censuses and curves: priors count
    // decided-against cases only; the booking census counts
    // charge cases only; the curves hold their anchors at 0
    // priors and their caps at the top.
    {
        RecCase ca[6];
        ca[0].used = true; ca[0].seed = 700u; ca[0].kind = 0;
        ca[0].state = 1; // citation upheld — a prior
        ca[1].used = true; ca[1].seed = 700u; ca[1].kind = 1;
        ca[1].state = 2; // charge dismissed — not a prior
        ca[2].used = true; ca[2].seed = 700u; ca[2].kind = 1;
        ca[2].state = 5; // charge guilty — a prior
        ca[3].used = true; ca[3].seed = 700u; ca[3].kind = 1;
        ca[3].state = 0; // charge pending — not a prior,
                         // but a filed charge case
        ca[4].used = true; ca[4].seed = 701u; ca[4].kind = 1;
        ca[4].state = 3; // another person's guilty charge
        ca[5].used = true; ca[5].seed = 700u; ca[5].kind = 0;
        ca[5].state = 0; // citation pending — neither
        if (RecPriorCountIn(ca, 6, 700u) != 2) return false;
        if (RecPriorCountIn(ca, 6, 701u) != 1) return false;
        if (RecPriorCountIn(ca, 6, 702u) != 0) return false;
        if (RecPriorCountIn(ca, 6, 0u) != 0) return false;
        if (RecChargeCaseCountIn(ca, 6, 700u) != 3)
            return false;
        if (RecChargeCaseCountIn(ca, 6, 701u) != 1)
            return false;
        if (RecChargeCaseCountIn(ca, 6, 702u) != 0)
            return false;
        if (CourtConvictPct(0) != 85) return false;
        if (CourtConvictPct(1) != 88) return false;
        if (CourtConvictPct(4) != 97) return false;
        if (CourtConvictPct(5) != 98) return false;
        if (CourtConvictPct(40) != 98) return false;
        if (CourtPunishMultPct(0) != 100) return false;
        if (CourtPunishMultPct(1) != 110) return false;
        if (CourtPunishMultPct(10) != 200) return false;
        if (CourtPunishMultPct(11) != 200) return false;
    }
    // B7 — Decision 6: the revoke spike is gone. The Hit and
    // Run (Victim Injured) row carries the modal revoke rate
    // of its own class (traffic felonies, derived from the
    // table itself here), and no charge in the table carries
    // a revoke chance above 100.
    {
        int32_t counts[512];
        for (auto& x : counts) x = 0;
        int32_t target = -1;
        for (int32_t i = 0; i < kClChargeCount; ++i) {
            const ClChargeDef& ch = kClCharges[i];
            if (ch.revokeChance < 0 || ch.revokeChance > 100)
                return false;
            const char* want = "(F)Hit and Run (Victim Injured)";
            const char* nm = ch.name;
            int32_t k = 0;
            while (want[k] && nm[k] == want[k]) ++k;
            if (want[k] == '\0' && nm[k] == '\0') target = i;
            if (nm[1] == 'F' && ch.suspChance >= 0 &&
                ch.revokeChance >= 0 && ch.revokeChance < 512)
                counts[ch.revokeChance]++;
        }
        if (target < 0) return false;
        int32_t modal = 0;
        for (int32_t v = 1; v < 512; ++v)
            if (counts[v] > counts[modal]) modal = v;
        if (modal != 100) return false;
        if (kClCharges[target].revokeChance != modal)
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
// (duty.cpp: (seed % 11) == 0). Illegal carry therefore exists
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
// Contraband (extended scan X-6, 2026-11-14): the Questions
// page always read PersonaRec.contraband as a pre-existing
// truth, but generation never derived it and its only writer
// was the generic API field handler — the over-denial branch
// was dead for every ambient driver, and the search rolls
// derived from nothing. Now derived in the same idiom as the
// firearm traits above: the p-files give no contraband rate
// (PC's per-ped list is decomp-proven, its rate is not), so
// the rate is the firearm-carry rate's class — 1 persona in
// 8 — on a DIFFERENT residue than carry's, so the two traits
// are independent dice. The value is a category bitmask
// (api.h PF_CONTRABAND): bit 0 = drugs, bit 1 = illicit
// goods; a carrier holds one category, sometimes both (the
// second bit reads a higher residue, 1-in-4 of carriers).
constexpr uint32_t kPersonaContrabandMod = 8;     // 1 in 8
constexpr uint32_t kPersonaContrabandResidue = 3;  // carries it
uint32_t PersonaSeedContraband(uint32_t seed) {
    if (seed == 0 ||
        seed % kPersonaContrabandMod != kPersonaContrabandResidue)
        return 0;
    uint32_t bits = 1u << ((seed / kPersonaContrabandMod) % 2u);
    if ((seed / 64u) % 4u == 0u)
        bits |= 1u << (1u - ((seed / kPersonaContrabandMod) % 2u));
    return bits;
}
// G-D2 (2026-11-14, the derivation sweep's serious one):
// identity used to be POSITIONAL — GeneratePersona seeded a
// ped from |round(x) + round(y)| of where he stood when first
// ensured, so the occupants of one car landed on equal or
// neighbouring seeds: the same surname in ~98% of pairs (the
// surname reads (seed/100) % 100), near-identical DOBs, and
// on an exact collision two different peds MERGED into one
// seed-keyed records identity (RecLivePersona returns the
// first match — court outcomes landed on the wrong twin).
// PC generates a random Persona per ped and stores it per
// ped. The mix keeps generation deterministic and seed-shaped
// — every consumer (name, DOB, the owner-gender bit, licence,
// the firearm traits above) already reads a full-range
// uint32 seed, and the ALPR plate-hash owner seeds already
// live in the same stores at full range — while making the
// seed per-PERSON:
//   seed = Finalize(posSum ^ model*K1 ^ counter*K2)
// posSum keeps a weak place flavour; the ped's model hash
// separates different people standing together; the session
// generation counter (GeneratePersona's, incremented once
// per generation and never reused within the session)
// separates even two peds of the SAME model at the SAME
// spot: distinct counters give distinct pre-finalizer values
// (multiplication by the odd K2 is a bijection on uint32),
// and the finalizer is itself a bijection (xorshift steps
// and odd multipliers are each invertible), so distinct
// inputs can never collide into one seed. The residue
// derivations downstream (% 5 / % 9 / % 11 for licence and
// wanted, % 8 / % 11 for the firearm traits, % 100 /
// % 100 / % 50 / % 12 / % 28 for name and DOB) read
// ~uniform residues off the mixed seed, so every shipped
// rate is preserved. A zero result is remapped: seed 0
// means "no persona" to the consumers.
uint32_t PersonaSeedMix(uint32_t posSum, uint32_t model,
                        uint32_t counter) {
    uint32_t x = posSum ^ (model * 0x9E3779B1u) ^
                 (counter * 0x85EBCA6Bu);
    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    if (x == 0) x = 0x9E3779B9u;
    return x;
}

// ---------- vehicle records (session cache, keyed by plate + model) -------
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
    g_cn.utcTime = nativeIsAvailable(0x735e0c24346de543ULL); // GET_UTC_TIME (CFIX-SCHED)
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
// G-D4 (2026-11-14): the cache key is plate AND model. The
// shipped find matched the plate alone and VehRecSlotFor
// silently overwrote the stored model on a repeat consult,
// so a recycled plate made a different car inherit the
// first car's owner / stolen / ALPR state. The scan below
// is pure (array in, index out) for the boot battery: a
// record matches when the plate matches AND the models
// agree — where a stored model of 0 (created before the
// car's model was known) agrees with any model, and a
// query model of 0 asks the plate-only question.
int32_t VehRecFindIn(const VehRec* arr, int32_t cap,
                     const char* plate, uint32_t model) {
    for (int32_t i = 0; i < cap; ++i) {
        if (!arr[i].used || !PlateEq(arr[i].plate, plate))
            continue;
        if (model == 0 || arr[i].model == 0 ||
            arr[i].model == model)
            return i;
    }
    return -1;
}
int32_t VehRecFind(const char* plate) {
    return VehRecFindIn(g_vehRecs, kVehRecCap, plate, 0);
}
int32_t VehRecFindFor(const char* plate, uint32_t model) {
    return VehRecFindIn(g_vehRecs, kVehRecCap, plate, model);
}
void VehRecFillDeterministic(VehRec& r) {
    const uint32_t h = PlateHash(r.plate);
    r.ownerSeed = h;
    r.insValid = (h % 100u) >= 15u;
    r.regValid = ((h / 100u) % 100u) >= 10u;
    r.stolen = ((h / 10000u) % 25u) == 0u;
    // Borrowed (his amendment, 2026-11-14): the same 1-in-25
    // rarity on a DIFFERENT slice of the same hash — the
    // quotient two digits higher (h/1000000 vs the stolen
    // roll's h/10000). Because 100 % 25 == 0, the stolen
    // residue is fixed by the hash's lower digit groups and
    // this one by the higher quotient, so the two rolls read
    // different parts of the hash and land independently.
    // Stolen wins a double hit: a stolen car is stolen, not
    // merely borrowed.
    r.borrowed = !r.stolen && ((h / 1000000u) % 25u) == 0u;
}
int32_t VehRecSlotFor(const char* plate, uint32_t model) {
    // G-D4: resolve THIS car — same plate + same model is
    // the existing record, byte-stable; a plate hit whose
    // stored model is a different real model is a DIFFERENT
    // vehicle and falls through to a fresh record of its
    // own (fresh deterministic fill for that plate+model)
    // instead of inheriting or overwriting. A stored model
    // of 0 is completed with the caller's model — filling a
    // blank, never overwriting a known model. A bound
    // record (G-D1) is only ever returned to consults for
    // its own model, and VehRecApplyDriverOwner refuses
    // rebinds besides, so no model-mismatch path can move
    // a bound owner.
    int32_t slot = VehRecFindFor(plate, model);
    if (slot >= 0) {
        if (model && !g_vehRecs[slot].model)
            g_vehRecs[slot].model = model;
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
// The owner's gender (Trap 1 of the derivation sweep): the
// seed-bit form was a coin flip, so once the owner IS a person
// with a persona, his gender comes from that persona — the
// live pool first (the driver in the seat), then the durable
// record (which generation wrote from the same live gender).
// Only the unbound plate-hash stranger, who has neither, keeps
// the seed bit.
int32_t VehOwnerGender(const VehRec& r) {
    if (PersonaRec* live = RecLivePersona(r.ownerSeed))
        return live->gender ? 1 : 0;
    const int32_t slot = RecFind(r.ownerSeed);
    if (slot >= 0) return g_recPersons[slot].gender ? 1 : 0;
    return int32_t((r.ownerSeed >> 9) & 1u);
}
// The live owner binding (G-D1): move a record's owner onto
// its driver. The pure decision (VehRecApplyDriverOwner)
// carries the stolen / borrowed / already-bound / seedless
// refusals, and the borrowed refusal lands HERE, before any
// migration: migration exists to rescue flags stamped on a
// PHANTOM owner, and it runs only when the binding actually
// changes the owner (the normal case). On a borrowed car the
// plate-hash stranger is the true owner — his record keeps
// his ALPR flags untouched, exactly as a stolen car's does.
// With migrateAlpr, an ALPR-stamped state on the old owner
// record (the record's own alprFlag >= 6 is the stamp's proof)
// moves onto the driver's durable record AND live persona
// BEFORE the owner pointer moves — if the driver's record
// cannot be ensured, the binding refuses outright rather than
// orphan the flag. The migration logs once, in stations.txt.
bool VehRecBindSlotPersona(int32_t slot, PersonaRec* driver,
                           bool migrateAlpr) {
    if (slot < 0 || slot >= kVehRecCap || !driver ||
        !driver->ready || driver->seed == 0)
        return false;
    VehRec& r = g_vehRecs[slot];
    if (!r.used || r.stolen || r.borrowed || r.ownerDriverBound)
        return false;
    const uint32_t oldSeed = r.ownerSeed;
    if (oldSeed == driver->seed) {
        r.ownerDriverBound = true;
        return false;
    }
    bool migrated = false;
    int32_t migWanted = 0, migLicense = 0;
    if (migrateAlpr && r.alprSet && r.alprFlag >= 6) {
        const int32_t oldSlot = RecFind(oldSeed);
        if (oldSlot >= 0) {
            const RecPerson from = g_recPersons[oldSlot]; // copy:
            // ensuring the driver's record may evict this slot
            const bool hadDriver = RecFind(driver->seed) >= 0;
            const int32_t drvSlot =
                RecEnsure(driver->seed, driver->gender);
            if (drvSlot < 0) return false; // never orphan a flag
            RecPerson& to = g_recPersons[drvSlot];
            if (!hadDriver) {
                // A first record starts from the live persona,
                // the RecFileCitation shape; the stamped field
                // then overrides it below.
                to.license = driver->license;
                to.wanted = driver->wanted;
                to.timesStopped = driver->timesStopped;
            }
            migrated = VehOwnerApplyAlprState(to, from, r.alprFlag);
            // The live persona carries the same state at the
            // window, so it takes the stamped field too.
            if (r.alprFlag == 6) {
                driver->wanted = from.wanted;
                migWanted = from.wanted;
            } else {
                driver->license = from.license;
                migLicense = from.license;
            }
            g_core.dirty = true;
            if (migrated) RecPersonsSave();
            RecSyncLog();
        }
    }
    if (!VehRecApplyDriverOwner(r, driver->seed)) return false;
    if (migrated) {
        StrBuf line;
        line.Add("owner bind: migrated flags plate=");
        line.Add(r.plate);
        line.Add(" flag=");
        line.Num(r.alprFlag);
        if (r.alprFlag == 6) {
            line.Add(" wanted=");
            line.Num(migWanted);
        } else {
            line.Add(" license=");
            line.Num(migLicense);
        }
        StopLogCp(line.buf);
    }
    return true;
}
// The vehicle form of the binding: the seated driver's
// EXISTING ready persona, or nothing. Never PersonaEnsureSlot
// — a creation site that meets many cars (the ALPR sweep)
// must not reserve pool records for drivers nobody will meet;
// a driver with no persona yet binds later, at the stop.
bool VehRecBindSlotVehicleDriver(int32_t slot, Vehicle veh,
                                 bool migrateAlpr) {
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) return false;
    ProbePhase2Natives();
    if (!g_p2n.seatPed) return false;
    const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1, false);
    if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv)) return false;
    Ped player = 0;
    if (PlayerReady(player) && drv == player) return false;
    PersonaRec* p = FindPersona(int32_t(drv));
    if (!p || !p->ready) return false;
    return VehRecBindSlotPersona(slot, p, migrateAlpr);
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
    // G-D4: adopt THIS car's record (plate + its model) — a
    // same-plate different-model record is another car's
    // truth and is not adopted.
    const int32_t slot =
        VehRecFindFor(plate, uint32_t(ENTITY::GET_ENTITY_MODEL(veh)));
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
    // G-D4: "existed" is about THIS car's record (plate +
    // model) — a same-plate record for a different model
    // does not make this car's record exist, and the record
    // VehRecSlotFor is about to create for it still takes
    // the creation binding below.
    const bool existed = VehRecFindFor(plate, model) >= 0;
    const int32_t slot = VehRecSlotFor(plate, model);
    // G-D1 creation binding: a record first created for a car
    // with a seated driver belongs to that driver (his existing
    // persona only — see VehRecBindSlotVehicleDriver). An
    // existing record is NOT rebound here: the stop's binding
    // is the rebind point, with the ALPR migration.
    if (!existed) VehRecBindSlotVehicleDriver(slot, veh, false);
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
    RecPersonName(r.ownerSeed, VehOwnerGender(r), out);
}
// Section 26's ownership truth for the stop car: the plate
// cache record, resolved the cache's own way — a record the
// computer or a Request ID already made is read as-is, and a
// first consult fills it deterministically from the plate
// hash (VehRecSlotFor) — then the G-D1 stop binding moves the
// owner onto the subject driver (unless the car is stolen),
// so the driver's ownership answer is the same whenever in
// the stop it is asked and can never disagree with the
// computer's vehicle card. False only when the plate itself
// cannot be read.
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
    // G-D1 stop binding: the subject (the stop's or contact's
    // driver) is this car's owner unless the car rolled stolen
    // — the binding runs here, at the ownership question, so
    // the answer is right even before a Request ID, and an
    // ALPR-stamped state on the old owner record migrates onto
    // the driver first (VehRecBindSlotPersona).
    VehRecBindSlotPersona(slot, SubjectPersona(), true);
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
    // X-17a: the plate the vehicle card was opened on — the
    // card's subject identity, re-validated at every read
    // (CompVehRecord). vehSlot alone is a bare cache index:
    // VehRecSlotFor recycles slot 0 wholesale under cache
    // pressure, and an index that is never checked against
    // its subject silently becomes another car's record.
    char vehPlate[16];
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
        // Decision 2: the card reads the licence as it stands
        // NOW — a served term restores before the copy.
        RecEvaluateSuspension(slot);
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
// The open vehicle card's record, re-validated at read —
// the Gate D idiom CompSubjRecord applies to the person
// card (subject key re-checked per read, never a bare cached
// index trusted). X-17a (extended scan, 2026-11-14): the
// shipped read checked only `used` on the cached slot, so a
// slot-0 wholesale recycle under ALPR-sweep cache pressure
// flipped the open card to another car's record under the
// original car's handle. The defence is the record's own
// identity key — the plate the card opened on (CompVehSlotOk)
// — plus the plate↔handle cross-check the audit noted was
// sitting unused beside it: while the card's vehicle still
// exists, its live plate must still be the card's plate. The
// owner seed is deliberately NOT part of the check: it
// legitimately moves under an open card (the G-D1 binding at
// selection itself writes it). False = the card's subject is
// gone; the card renders its shipped unavailable state.
bool CompVehRecord(VehRec& out) {
    CompUi& u = g_comp;
    if (u.vehSlot < 0 || u.vehPlate[0] == '\0') return false;
    const VehRec& vr = g_vehRecs[u.vehSlot];
    if (!CompVehSlotOk(vr, u.vehPlate)) return false;
    if (u.vehHandle && ENTITY::DOES_ENTITY_EXIST(u.vehHandle)) {
        char now[16];
        if (VehPlateOf(u.vehHandle, now, 16) &&
            !PlateEq(now, u.vehPlate))
            return false;
    }
    out = vr;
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
                    // Decision 2: the list's licence column is
                    // a licence read — evaluate the term first.
                    if (slot >= 0) RecEvaluateSuspension(slot);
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
            VehRec vr;
            if (!CompVehRecord(vr)) {
                ClRow& r = CompRowAdd();
                r.label.Add("Vehicle record unavailable");
                break;
            }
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
                // CF-10: the filed age rides the label, so
                // two filings of the same charge read as two
                // filings, not one line twice.
                RecFiledAgeSuffix(c, r.label);
                // CFIX-SCHED: and its hearing distance — the
                // pending list is a schedule now, not a
                // worklist.
                RecDueSuffix(c, r.label);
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
// CFIX-SCHED: the row press is PC's force-hearing now —
// publication normally happens on the wall-clock schedule
// (CourtPublishPoll); pressing a pending row hears that case
// immediately, exactly LSPDFR+'s Insert-key shape. The
// adjudicator is unchanged.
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
    if (r.priors > 0) {
        // Court memory made visible on the result page — the
        // surface that already shows the verdict's reasoning.
        StrBufT<192> pl;
        pl.Add("Priors on record: ");
        pl.Num(r.priors);
        pl.Add(" — weighed in this outcome");
        CompResultLine(line++, pl.buf);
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
            if (RecCaseFindPending(rec.seed, 0, row.action) >= 0) {
                // CF-4: the officer is told the truth — a
                // re-press of a pending filing is not a
                // second filing.
                StrBuf m;
                m.Add("Already on file: ");
                m.Add(kClCitations[row.action].name);
                Notify(m.buf);
            } else if (RecFileCitation(rec.seed, row.action, -1)) {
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
            if (RecCaseFindPending(rec.seed, 1, row.action) >= 0) {
                StrBuf m;
                m.Add("Already on file: ");
                m.Add(kClCharges[row.action].name);
                Notify(m.buf);
            } else if (RecFileCharge(rec.seed, row.action)) {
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
                // X-17a: capture the card's subject identity
                // beside the slot — CompVehRecord re-validates
                // the slot against this plate at every read.
                int32_t pi = 0;
                while (plate[pi] && pi < 15) {
                    u.vehPlate[pi] = plate[pi];
                    ++pi;
                }
                u.vehPlate[pi] = '\0';
                const uint32_t model =
                    uint32_t(ENTITY::GET_ENTITY_MODEL(v));
                const bool existed =
                    VehRecFindFor(plate, model) >= 0; // G-D4
                u.vehSlot = VehRecSlotFor(plate, model);
                // G-D1: a record first created by this lookup
                // for a driven car belongs to its driver; the
                // stop's own car additionally takes the stop
                // binding (with the ALPR migration) even when
                // the record already existed, so the card's
                // owner row and driver row agree on the spot.
                if (!existed)
                    VehRecBindSlotVehicleDriver(u.vehSlot, v,
                                                false);
                if (StopActive() && v == g_stop.veh)
                    VehRecBindSlotPersona(u.vehSlot,
                                          StopDriverPersona(),
                                          true);
            } else {
                u.vehSlot = -1;
                u.vehPlate[0] = '\0';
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
    u.vehPlate[0] = '\0';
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
        g_place.active)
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

