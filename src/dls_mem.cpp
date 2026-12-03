// LSPDNX — DLS memory backend: svc/Dm helpers, signatures, the
// scan, table access, and stage application.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (DLS memory sections).
#include "core.h"
#include "custody.h"
#include "dls.h"
#include "menu.h"
#include "duty.h"
#include "pullover.h"
#include "dls_mem.h"
#include "data_tables.h"
// loadout_tables.h carries statics this TU does not use (kAgencyShort);
// -Werror is uniform across units, so silence that one diagnostic
// for this one include.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "loadout_tables.h"
#pragma GCC diagnostic pop
#include "dutyflow_tables.h"

// ---------- Horizon svcQueryMemory (svc 0x6), stub in svc.s ----------
struct MemInfo {
    uint64_t address;
    uint64_t size;
    uint32_t type;
    uint32_t attribute;
    uint32_t permission;
    uint32_t ipc_refs;
    uint32_t device_refs;
    uint32_t padding;
};
extern "C" uint32_t rb_query_memory(MemInfo* info, uint32_t* page,
                                    uint64_t address);

// ---------- memory validation (probe helpers, Dm-prefixed) -----------
uint32_t DmQueryInfo(uint64_t addr, MemInfo& out) {
    uint32_t page = 0;
    return rb_query_memory(&out, &page, addr);
}
bool DmQueryRange(uint64_t addr, uint64_t size, bool needWrite) {
    if (!addr || size == 0 || addr > UINT64_MAX - size) return false;
    MemInfo m{};
    if (DmQueryInfo(addr, m) != 0) return false;
    const uint32_t want = needWrite ? 2u : 1u;
    return (m.permission & want) && addr >= m.address &&
           addr + size <= m.address + m.size;
}
bool DmReadable(uint64_t addr, uint64_t size) {
    return DmQueryRange(addr, size, false);
}
uint32_t DmReadU32(uint64_t addr) {
    return *reinterpret_cast<volatile uint32_t*>(addr);
}
// Validated bulk read in 0x100 sub-chunks (the probe line's
// ReadBytes): unreadable sub-chunks are zero-filled so offsets stay
// uniform. Returns true if any byte was read.
bool DmReadBytes(uint64_t addr, uint64_t size, uint8_t* out) {
    bool any = false;
    for (uint64_t off = 0; off < size; off += 0x100) {
        uint64_t n = size - off;
        if (n > 0x100) n = 0x100;
        if (addr && DmReadable(addr + off, n)) {
            const volatile uint8_t* p =
                reinterpret_cast<const volatile uint8_t*>(addr + off);
            for (uint64_t i = 0; i < n; ++i) out[off + i] = p[i];
            any = true;
        } else {
            for (uint64_t i = 0; i < n; ++i) out[off + i] = 0;
        }
    }
    return any;
}
// One validated 32-bit store; the read-back is the proof.
bool DmWriteWord32(uint64_t addr, uint32_t value, uint32_t& readback) {
    readback = 0;
    if (!addr || !DmQueryRange(addr, 4, true)) return false;
    *reinterpret_cast<volatile uint32_t*>(addr) = value;
    __asm__ volatile("" ::: "memory");
    readback = DmReadU32(addr);
    return true;
}
uint32_t DmBufU32(const uint8_t* b, uint64_t off) {
    return uint32_t(b[off]) | (uint32_t(b[off + 1]) << 8) |
           (uint32_t(b[off + 2]) << 16) | (uint32_t(b[off + 3]) << 24);
}

// ---------- settings-table geometry (DLS-MEMORY.md §5k/§6) -----------
constexpr uint64_t kDmRecordSize = 0x48;         // one EmergencyLight
constexpr uint64_t kDmFlashSeqOff = 0x20;        // FlashSeq in a record
// Phase 4 compose word offsets (record-relative; kDmPhaseOff /
// kDmF18Off / kDmColorOff live in dls_mem.h): flashiness speed,
// the direction/sync tail word, and the corona intensity word.
constexpr uint64_t kDmSpeedOff = 0x1C;
constexpr uint64_t kDmTailOff = 0x24;
constexpr uint64_t kDmCoronaOff = 0x28;
                                                 // the face-split value
                                                 // (Steadybar v13 proof:
                                                 // it selects which face
                                                 // of a lamp glows)
                                                 // float in a record
                                                 // (the Steadybar recipe's
                                                 // 2.0; the editor's
                                                 // steadyf= field)
// header record: a PER-SETTING sequencer rate (150..300 across the
// settings in the run 6.1 captures — 220 only on ids 1/7/13), NOT a
// validity constant. Observed for diagnostics (self-test rate=),
// never gated on.

// ---------- main-module identification (host Memory::Initialize) -----
constexpr uint64_t kMainTextSize = 0x29f0000;
constexpr uint64_t kMainImageSpan = 0x3f00000;
constexpr uint64_t kFpSpanEnd = 0x2635d08 + 16;
struct DmFingerprint {
    uint32_t offset;
    uint8_t bytes[16];
};
constexpr DmFingerprint kMainFingerprints[] = {
    {0x2633e40, {0xff, 0x43, 0x5, 0xd1, 0xfd, 0x7b, 0xf, 0xa9, 0xfc, 0x6f,
                 0x10, 0xa9, 0xfa, 0x67, 0x11, 0xa9}},
    // fp #1 = binding::native_register prologue. Byte 4 is 0xf8
    // (`stp x24, x23, [sp, #16]`): verified against the game ELF and
    // bindings.hpp. Probes v2/v3 shipped 0x0f here (typo) — see the
    // round-4 header in src5. build.sh audits this table.
    {0x2635d08, {0xfe, 0x67, 0xbc, 0xa9, 0xf8, 0x5f, 0x1, 0xa9, 0xf6, 0x57,
                 0x2, 0xa9, 0xf4, 0x4f, 0x3, 0xa9}},
    {0x2634444, {0x68, 0x4f, 0x40, 0x38, 0xac, 0x2, 0x18, 0xcb, 0x6a, 0xf3,
                 0x5f, 0x38, 0x8c, 0xfd, 0x43, 0xd3}},
    {0x26332dc, {0xe8, 0x3, 0x1f, 0xaa, 0x9, 0xbd, 0x0, 0xf0, 0x29, 0x81,
                 0x8, 0x91, 0x1f, 0x20, 0x3, 0xd5}},
    {0x1020480, {0x8, 0x72, 0x1, 0xf0, 0x9, 0x0, 0x40, 0xf9, 0x8, 0xe5,
                 0x49, 0xb9, 0x28, 0x1, 0x0, 0xb9}},
};
int32_t DmFpPopCount(uint32_t mask) {
    int32_t n = 0;
    for (int i = 0; i < 5; ++i)
        if (mask & (1u << i)) ++n;
    return n;
}
uint32_t DmFingerprintMask(uint64_t base, uint64_t span) {
    uint32_t mask = 0;
    for (int i = 0; i < 5; ++i) {
        const auto& f = kMainFingerprints[i];
        if (uint64_t(f.offset) + sizeof(f.bytes) > span) continue;
        if (!DmReadable(base + f.offset, sizeof(f.bytes))) continue;
        const auto* code =
            reinterpret_cast<const uint8_t*>(base + f.offset);
        bool ok = true;
        for (size_t j = 0; j < sizeof(f.bytes); ++j)
            if (code[j] != f.bytes[j]) { ok = false; break; }
        if (ok) mask |= (1u << i);
    }
    return mask;
}

// ---------- the signatures (XOR-masked; probe-verbatim) ----------------
// The nine fleet-unique siren settings decoded from the port's
// carcols (update.rpf switch/data/carcols.nmt), colors in siren-id
// order 1..20 per setting, from the kDlsFleet tables above.
// build.sh AUDITS this masked table against kDlsFleet before
// compiling: it unmasks with SigMask() and compares every word, so
// a transcription slip in either table fails the build instead of
// shipping. SigWord(s, i) = kSigMasked[s][i] ^ SigMask(s, i) =
// 0xRRGGBB. (The mask keeps the scanner's own signature bytes from
// appearing in memory as matchable color runs.)
constexpr int kSigSettings = 9;
constexpr int32_t kSigIds[kSigSettings] = {1, 2, 4, 5, 6, 7, 8, 12, 13};
uint32_t SigMask(int s, int i) {
    uint32_t m = uint32_t(s * 20 + i + 1) * 0x9E3779B1u;
    m ^= m >> 15;
    m *= 0x85EBCA6Bu;
    m ^= m >> 13;
    return m;
}
constexpr uint32_t kSigMasked[kSigSettings][kSigLights] = {
    {  // setting 1
        0xf27ebd04u, 0xff36e3a5u, 0xcfee1e0eu, 0x858c2eaau, 0xc1f5b2d7u,
        0x8f40e50eu, 0x7583e7cfu, 0x90ff57b4u, 0xd4d9b935u, 0x09d37db3u,
        0x73044f73u, 0x0f6189e2u, 0x8f48412bu, 0x70e3e579u, 0x9aa11de3u,
        0x3cb890a1u, 0xdca5b497u, 0xc304123au, 0xfc3d15ddu, 0x9969f184u,
    },
    {  // setting 2
        0x7b4cedb5u, 0x53e63cb7u, 0x103aec9cu, 0x1f3d1f3au, 0x2cd9670cu,
        0x1e6794a9u, 0x988466f2u, 0x4cfcbca3u, 0xa059722fu, 0x344bc239u,
        0xb41857efu, 0x0eb78e6du, 0xe595b858u, 0x4d86cc60u, 0x30151053u,
        0x86003b75u, 0x0804a3ebu, 0x639cebeau, 0x3fc05f45u, 0x3325eff6u,
    },
    {  // setting 4
        0x5a75cddfu, 0xe88e7962u, 0xfc8e5fc6u, 0x97b6a957u, 0x70418377u,
        0xa69aa0cfu, 0x347fb2c3u, 0x59c06152u, 0x583c8b55u, 0xdec02f1du,
        0x88e051ebu, 0xc3e583dbu, 0x068f605du, 0x4b3e4e63u, 0x932c9fe3u,
        0x1f1698f4u, 0x7d6c04d8u, 0x32a22a36u, 0xa622bdf7u, 0x5a7d2538u,
    },
    {  // setting 5
        0xf6ae8422u, 0x69384425u, 0xe0e9209au, 0xb19d8a94u, 0x1e239ef3u,
        0xcafc464eu, 0x4a47e245u, 0x9b38bdc1u, 0x4a2bc40au, 0xf4076c16u,
        0x059e3536u, 0x0cf79cebu, 0xae54bd90u, 0x7dddd899u, 0xe1185f64u,
        0xc7c63dd4u, 0x1850c376u, 0x7e814775u, 0x0ed49e11u, 0xfbe6df5cu,
    },
    {  // setting 6
        0xe2378da2u, 0x3afa2c89u, 0xc46d486au, 0xeb567260u, 0x33e45720u,
        0x13afa0d7u, 0x67063da1u, 0xb4805239u, 0x43840581u, 0xd2897d29u,
        0x7d7b23f7u, 0xd2556866u, 0x29554419u, 0xee167071u, 0x8caff69du,
        0xa36bec9eu, 0x1ec9d900u, 0x37901da4u, 0x0eb4e46du, 0xd7cc3245u,
    },
    {  // setting 7
        0x552fbb91u, 0xa5e80707u, 0xcbe526cfu, 0x86dc0ab7u, 0xeef53392u,
        0x78e86aebu, 0x46439a89u, 0x976391c7u, 0x93f520a5u, 0xbc81e469u,
        0x265fcd84u, 0xaa189598u, 0x25754410u, 0xfbd966b0u, 0xfd4fc455u,
        0xf969b0ddu, 0xcb4bc614u, 0x4d5276eeu, 0x8f2ba4e1u, 0xb5e42671u,
    },
    {  // setting 8
        0x146996fcu, 0x076e252eu, 0xe4b4fd80u, 0x5989d9eau, 0x2c6b9a8au,
        0xb11c8ba9u, 0x70a20fadu, 0x53e727c2u, 0xf5a50aa6u, 0xc10976dcu,
        0x6e1c507eu, 0xb0827704u, 0xf911da6bu, 0x1a4be7feu, 0x1c4c8b64u,
        0xbcdc68dfu, 0x423a4571u, 0xb094d87du, 0xa6370be6u, 0x6f16b225u,
    },
    {  // setting 12
        0xd5d11dceu, 0xfbde59c4u, 0xd662c439u, 0x1810ccd7u, 0xee8e0701u,
        0x5da187dfu, 0xd16b97a5u, 0x8f1deee3u, 0xce3a37a8u, 0xc338bec9u,
        0x8853e18fu, 0xf95139e7u, 0xf7023cd6u, 0xc633c8bcu, 0xe1f53cd1u,
        0xfcfd7bebu, 0x6c8a8fb5u, 0x87841792u, 0x12d9e0b1u, 0xf63a4bb8u,
    },
    {  // setting 13
        0xd9081836u, 0xc5661e45u, 0x935104c9u, 0x670e9f2fu, 0x90a9168eu,
        0x0f14dba7u, 0x73ad9015u, 0xf219b883u, 0x519fbe9cu, 0x82894ed8u,
        0x979bcb4eu, 0xadb0505cu, 0xadbd5833u, 0xc10fcffcu, 0xba8d26f2u,
        0xee0fb083u, 0xab1a64dcu, 0x0cde68f2u, 0x07c5138bu, 0x96312aeeu,
    },
};
// The expected color word (0xRRGGBB) at (setting, light index), in
// the requested byte order (order 0 = as stored, RGB; order 1 =
// byte-swapped within the RGB triple, BGR).
uint32_t SigColor(int s, int i, int order) {
    const uint32_t rgb = kSigMasked[s][i] ^ SigMask(s, i);
    if (!order) return rgb;
    return ((rgb & 0xffu) << 16) | (rgb & 0xff00u) |
           ((rgb >> 16) & 0xffu);
}
// Fast gate: is this masked word (top byte wildcarded) ANY color of
// ANY fleet setting? Only 16 distinct RGB values exist across all
// nine tables (build audit prints the set). BGR forms are checked
// by the matcher start logic via SigColor directly.
bool ColorKnownRgb(uint32_t mw) {
    switch (mw) {
        case 0xFF0A0Au: case 0xFF0300u: case 0x000AFFu: case 0x0A0AFFu:
        case 0xFFFFFFu: case 0xFF0A00u: case 0xE11900u: case 0x0016FFu:
        case 0xFF7B00u: case 0xE07800u: case 0xFF1405u: case 0x2130FFu:
        case 0x0011C9u: case 0xFF1421u: case 0x007FFFu: case 0x47A0FFu:
            return true;
        default: return false;
    }
}
bool ColorKnownBgr(uint32_t mw) {
    switch (mw) {
        case 0x0A0AFFu: case 0x0003FFu: case 0xFF0A00u: case 0xFF0A0Au:
        case 0xFFFFFFu: case 0x000AFFu: case 0x0019E1u: case 0xFF1600u:
        case 0x007BFFu: case 0x0078E0u: case 0x0514FFu: case 0xFF3021u:
        case 0xC91100u: case 0x2114FFu: case 0xFF7F00u: case 0xFFA047u:
            return true;
        default: return false;
    }
}
bool ColorKnownAny(uint32_t mw) {
    return ColorKnownRgb(mw) || ColorKnownBgr(mw);
}
int SettingIndexOfId(uint32_t id) {
    for (int s = 0; s < kSigSettings; ++s)
        if (uint32_t(kSigIds[s]) == id) return s;
    return -1;
}

// ---------- backend state ----------------------------------------------
DlsMemState g_dlsMem;

// base-walk candidate table (anchor fallback), probe shape
struct DmBaseCand {
    uint64_t base = 0;
    uint64_t size = 0;
    uint32_t perm = 0;
    uint32_t index = 0;
    uint32_t fpMask = 0;
};
constexpr int32_t kDmMaxBaseCands = 24;
DmBaseCand g_dmBaseCands[kDmMaxBaseCands];
int32_t g_dmBaseCandCount = 0;

// collected region table (probe RegionRec shape)
struct DmRegionRec {
    uint64_t base;
    uint64_t size;
    uint32_t type;
    uint32_t perm;
    int32_t disp;  // kDmDisp*
    int32_t pad;
};
enum DmDisp : int32_t {
    kDmDispScan = 0,
    kDmDispModule = 1,
    kDmDispOwn = 2,
    kDmDispUnread = 3,
};
constexpr int32_t kDmMaxRegions = 8192;
DmRegionRec g_dmRegions[kDmMaxRegions];
int32_t g_dmRegionCount = 0;

// found settings blocks (from F2 full-20 strongs), probe shape:
// every F2 strong IS a full 20-light EmergencyLight array; its
// implied array base is the base of light record 0, so the setting
// BLOCK (header record first) sits at arrayBase - 0x48.
struct DmFoundBlock {
    uint64_t block;    // header-record address
    uint64_t color0;   // address of light 0's color word
    int32_t settingId;
    int32_t order;     // 0 RGB, 1 BGR
    int32_t regionIdx;
};
constexpr int32_t kDmMaxFoundBlocks = 64;
DmFoundBlock g_dmBlocks[kDmMaxFoundBlocks];
int32_t g_dmBlockCount = 0;
// Complete-table runs the scan has proven (§7 proof) and
// recorded as clusters (BLOCKPICK, 2026-11-16): the census
// continues past the first proof so a competing complete run
// is on record for DlsMemBlockFor's cluster pick; the scan
// finishes on the second proof — two complete runs is the
// whole ambiguity the pick ever has to arbitrate.
int32_t g_dmClusterCount = 0;
constexpr int32_t kDmMaxClusters = 2;

// The optimized locate (§7), defined below with the table-access
// section and the scan execution: the §6 block check (buffered
// form), the inline full-table proof, and the scan finisher the
// early exit calls from inside the matcher.
bool DmCheckBlock(int32_t id, uint64_t block, uint32_t* buf);
bool DmValidateTableAt(uint64_t anchorBlock, int32_t anchorId);
void DmFinishScan(bool early);

void DmNoteFoundBlock(uint64_t color0Addr, uint64_t arrayBase,
                      int32_t settingId, int32_t order,
                      int32_t regionIdx) {
    const uint64_t block = arrayBase - 0x48;
    if (!block) return;
    for (int i = 0; i < g_dmBlockCount; ++i)
        if (g_dmBlocks[i].block == block) return;
    // Table proof (§7): an order-0 strong of the biased walk
    // may put a whole fleet table on record — but only by
    // proving it, not just itself: the candidate and every
    // fleet block derived from it by the 0x5E8 pitch must pass
    // the §6 check in full (DmValidateTableAt). Run 9's
    // duplicate caveat was about PARTIAL copies (a setting-1
    // block differing in one hash-like field, run 6.1) — such
    // a fragment cannot produce the other eight fleet blocks
    // at their pitches with exact headers and colors, so it
    // fails here. A candidate that fails is NOT recorded — a
    // partial copy's block must never win DlsMemBlockFor's
    // pick over the live table found later — and the scan
    // resumes past it: the worst case is the old full scan,
    // never fail-dark from a rejected candidate.
    // Census (BLOCKPICK, 2026-11-16): a proven run used to end
    // the scan on the spot (§7's early exit), committing every
    // id's pick to that one run. The §6 proof is a content
    // check — a COMPLETE second copy of the table (the mapped
    // carcols resource image class: genuine stock bytes at the
    // right pitches in a mapping the game does not render
    // from) passes it exactly as the live table does, so on
    // boots where such a copy is crossed first it took every
    // pick and the applies landed on a table nothing renders
    // (the fbi/fbi2 setting-12 failure: verify green, writes
    // read back, stock on the car). A proven run is therefore
    // recorded as a cluster and the walk CONTINUES, so a
    // competing complete run is on record too and
    // DlsMemBlockFor can arbitrate between clusters; the scan
    // finishes on the second proof (kDmMaxClusters) or at the
    // walk's natural end.
    if (order == 0 && !g_dlsMem.finished &&
        g_dmClusterCount < kDmMaxClusters &&
        g_dmBlockCount + kSigSettings <= kDmMaxFoundBlocks) {
        if (DmValidateTableAt(block, settingId)) {
            for (int s = 0; s < kSigSettings; ++s) {
                const int32_t id = kSigIds[s];
                const int64_t delta =
                    int64_t(id - settingId) *
                    int64_t(kDmSettingBlockSize);
                const uint64_t derived = block + uint64_t(delta);
                // dedupe: a derived block may already be on
                // record (an individual note of the same array
                // crossed earlier in the walk)
                bool seen = false;
                for (int i = 0; i < g_dmBlockCount; ++i)
                    if (g_dmBlocks[i].block == derived) {
                        seen = true;
                        break;
                    }
                if (seen) continue;
                DmFoundBlock& fb = g_dmBlocks[g_dmBlockCount++];
                fb.block = derived;
                fb.color0 = id == settingId ? color0Addr : 0;
                fb.settingId = id;
                fb.order = 0;
                fb.regionIdx = regionIdx;
            }
            if (++g_dmClusterCount >= kDmMaxClusters)
                DmFinishScan(true);
            return;
        }
        ++g_dlsMem.scanRejects;
        g_dlsScanLog.rejects = g_dlsMem.scanRejects;
        g_stationLogDirty = true;
        g_dlsMem.diagDirty = true;
        return;
    }
    if (g_dmBlockCount >= kDmMaxFoundBlocks) return;
    DmFoundBlock& fb = g_dmBlocks[g_dmBlockCount++];
    fb.block = block;
    fb.color0 = color0Addr;
    fb.settingId = settingId;
    fb.order = order;
    fb.regionIdx = regionIdx;
}

// per-id verification state: 0 unknown, 1 verified, 2 failed
int32_t g_dlsMemIdState[16] = {};
// the active id's original block (restore source) + readback scratch
uint32_t g_dlsMemSnap[kDmSettingBlockSize / 4];
uint32_t g_dlsMemReadback[kDmSettingBlockSize / 4];
int32_t g_dlsMemSnapId = 0;
bool g_dlsMemSnapValid = false;

// The early exit's inline proof (§7): EVERY fleet id's block,
// derived from the candidate by the 0x5E8 pitch (the design's
// own locator math, §5q/§6), passes the §6 check in full —
// header count, header id, all 20 colors, read directly from
// memory into the readback scratch (never the snapshot buffer:
// snapshot semantics belong to the apply path, and this proof
// runs before any apply exists). Kilobytes, not gigabytes: 9
// blocks x 0x5E8. One block addressing every id is the table's
// own structure (§5k: one contiguous run, ids ascending), so a
// candidate that cannot produce all nine at their pitches is
// not the fleet's table, whatever its own block matched.
bool DmValidateTableAt(uint64_t anchorBlock, int32_t anchorId) {
    for (int s = 0; s < kSigSettings; ++s) {
        const int32_t id = kSigIds[s];
        const int64_t delta = int64_t(id - anchorId) *
                              int64_t(kDmSettingBlockSize);
        if (delta < 0 && uint64_t(-delta) >= anchorBlock)
            return false;
        if (!DmCheckBlock(id, anchorBlock + uint64_t(delta),
                          g_dlsMemReadback))
            return false;
    }
    return true;
}

// ---------- base search: sliced probe FindMainBase ---------------------
void DmRecordBaseCand(const MemInfo& info, uint32_t index,
                      uint32_t mask) {
    DmBaseCand c;
    c.base = info.address;
    c.size = info.size;
    c.perm = info.permission;
    c.index = index;
    c.fpMask = mask;
    if (g_dmBaseCandCount < kDmMaxBaseCands) {
        g_dmBaseCands[g_dmBaseCandCount++] = c;
        return;
    }
    int minAt = 0;
    for (int i = 1; i < kDmMaxBaseCands; ++i)
        if (g_dmBaseCands[i].size < g_dmBaseCands[minAt].size) minAt = i;
    if (c.size > g_dmBaseCands[minAt].size) g_dmBaseCands[minAt] = c;
}
// Merged-VMA fallback: fingerprint #4's pattern is the anchor.
uint64_t DmAnchorScan(const DmBaseCand& c) {
    const auto& anchor = kMainFingerprints[4];
    if (c.size < uint64_t(anchor.offset) + sizeof(anchor.bytes))
        return 0;
    if (!DmReadable(c.base, c.size)) return 0;
    const auto* p = reinterpret_cast<const uint8_t*>(c.base);
    const uint64_t limit = c.size - sizeof(anchor.bytes);
    for (uint64_t pos = 0; pos <= limit; pos += 4) {
        if (p[pos] != anchor.bytes[0]) continue;
        bool ok = true;
        for (size_t j = 1; j < sizeof(anchor.bytes); ++j)
            if (p[pos + j] != anchor.bytes[j]) { ok = false; break; }
        if (!ok || pos < uint64_t(anchor.offset)) continue;
        const uint64_t implied = c.base + (pos - anchor.offset);
        if (DmFingerprintMask(implied, c.base + c.size - implied) ==
            0x1f)
            return implied;
    }
    return 0;
}
void DmBaseFinish() {
    DlsMemState& m = g_dlsMem;
    uint64_t found = m.foundBase;
    if (!found && m.quorumBase) found = m.quorumBase;
    if (!found) {
        // anchor fallback over the largest recorded candidates
        int order[kDmMaxBaseCands];
        for (int i = 0; i < g_dmBaseCandCount; ++i) order[i] = i;
        for (int i = 1; i < g_dmBaseCandCount; ++i) {
            const int t = order[i];
            int j = i - 1;
            while (j >= 0 &&
                   g_dmBaseCands[order[j]].size < g_dmBaseCands[t].size) {
                order[j + 1] = order[j];
                --j;
            }
            order[j + 1] = t;
        }
        for (int r = 0; r < g_dmBaseCandCount && !found; ++r) {
            const DmBaseCand& c = g_dmBaseCands[order[r]];
            if (c.fpMask == 0x1f || c.size < kFpSpanEnd ||
                c.size > 0x8000000)
                continue;
            found = DmAnchorScan(c);
        }
    }
    m.mainBase = found;
    m.baseDone = true;
    // No phase step here: the merged walk's finish runs
    // DmCollectFinish immediately after (same tick), which sets
    // phase 2 — the old two-walk sequence's phase 1 is gone.
}
void DmCollectFinish();
// The merged walk (§7): the probe shipped TWO full memory-map
// walks before scanning — FindMainBase, then CollectRegions —
// each up to 512 svcQueryMemory calls per tick over the same
// map. They are the same walk: every region the base search
// inspects is a region the collect records. One pass now does
// both, feeding each MemInfo to the base logic (fingerprint
// masks, candidate table, found/quorum bookkeeping — verbatim)
// and to the region table (verbatim). What each walk proved is
// unchanged; the base finish and the collect finish run in the
// old order at walk end. The one behavioral trade: the base
// search's found-early-out (mask == 0x1f ended walk one on the
// spot) is gone — the walk must complete for the region table
// anyway, and the price is bounded by the remainder of ONE
// walk (~4 ticks at 512 iterations), against a whole second
// walk saved. Base and region table now also describe the SAME
// map snapshot, where the two walks could straddle a remap.
void DmWalkFinish() {
    DmBaseFinish();
    DmCollectFinish();
}
void DmWalkStep() {
    DlsMemState& m = g_dlsMem;
    for (int iter = 0; iter < 512; ++iter) {
        MemInfo info{};
        uint32_t page = 0;
        const uint32_t r =
            rb_query_memory(&info, &page, m.collectCursor);
        if (r != 0 || !info.size) { DmWalkFinish(); return; }
        // region collect (probe CollectRegions record, verbatim)
        if (g_dmRegionCount < kDmMaxRegions) {
            DmRegionRec& rec = g_dmRegions[g_dmRegionCount++];
            rec.base = info.address;
            rec.size = info.size;
            rec.type = info.type;
            rec.perm = info.permission;
            rec.disp = kDmDispScan;
            rec.pad = 0;
        } else {
            m.collectOverflow = true;
            DmWalkFinish();
            return;
        }
        // base search (probe FindMainBase logic, verbatim — the
        // found case records instead of finishing early; see the
        // merge note above)
        const bool isType3 = (info.type & 0xff) == 3;
        const bool isRx = (info.permission & 5) == 5;
        uint32_t mask = 0;
        if ((isType3 || isRx) && info.size >= kFpSpanEnd)
            mask = DmFingerprintMask(info.address, info.size);
        if (isType3) {
            const int hits = DmFpPopCount(mask);
            if (hits > m.bestHits) {
                m.bestHits = hits;
                m.bestBase = info.address;
            }
        }
        if (isType3 || mask != 0)
            DmRecordBaseCand(info, m.baseIndex, mask);
        if (mask != 0 && info.permission == 5) {
            if (mask == 0x1f) {
                if (!m.foundBase) m.foundBase = info.address;
            } else if (!m.quorumBase && DmFpPopCount(mask) >= 4) {
                m.quorumBase = info.address;
                m.quorumMask = mask;
            }
        }
        const uint64_t next = info.address + info.size;
        if (next <= m.collectCursor) { DmWalkFinish(); return; }
        m.collectCursor = next;
        ++m.baseIndex;
        if (m.baseIndex >= 16384) { DmWalkFinish(); return; }
    }
}

// ---------- region collect + dispositions (probe v6.1 design) ----------
// The svcQueryMemory walk is NOT address-ordered in its
// dispositions' effect (run 6), so the map is first collected
// verbatim, then sorted by base, then deduped; dispositions and
// execution read ONLY the table.
constexpr uint64_t kDmGroupSpanMax = 0x2000000;  // 32 MiB
constexpr uint64_t kDmModuleShapeMax = 0x2000000;

// Module-image detection (§5g exclusion, structural form): a
// region group led by an RX type-3 region that carries the
// standard loaded-module header — the s32 at text+4 points at the
// "MOD0" magic — or that is of module shape (RX, type 3,
// <= 32 MiB).
bool DmIsModuleStart(const MemInfo& info, bool& viaMod0) {
    viaMod0 = false;
    if ((info.type & 0xff) != 3) return false;
    if ((info.permission & 5) != 5) return false;  // RX
    if (info.size < 0x1000) return false;
    if (DmReadable(info.address, 8)) {
        const int32_t off = int32_t(DmReadU32(info.address + 4));
        if (off > 0 && off < 0x1000000) {
            const uint64_t at = info.address + uint64_t(off);
            if (DmReadable(at, 4) && DmReadU32(at) == 0x30444f4du) {
                viaMod0 = true;
                return true;
            }
        }
    }
    return info.size <= kDmModuleShapeMax;
}
// Follower shape test (the v6.1 grouping rule): may region r
// extend the open module group? Only gap-shaped regions (perm 0,
// type 0) and image-segment-shaped regions (type 3/4 with segment
// permissions) qualify. A type-5 region (the game's heap / alias
// mappings, where every prior run's objects live) NEVER qualifies.
bool DmFollowerShape(const DmRegionRec& r) {
    const uint32_t t = r.type & 0xff;
    if (r.perm == 0 && t == 0) return true;   // reserved gap
    if (t == 5) return false;                 // heap/alias: never
    if (t != 3 && t != 4) return false;       // image segments: 3/4
    return r.perm == 0 || r.perm == 1 || r.perm == 3 || r.perm == 5;
}
// Own-image anchors: the masked signature table (rodata) and the
// backend state (bss/data) bracket our own image; their regions
// are excluded from the scan.
void DmComputeOwnAnchors() {
    MemInfo mi{};
    uint64_t codeBase = 0, codeSize = 0, dataBase = 0, dataSize = 0;
    const uint64_t sigAddr =
        reinterpret_cast<uint64_t>(&kSigMasked[0][0]);
    if (DmQueryInfo(sigAddr, mi) == 0) {
        codeBase = mi.address;
        codeSize = mi.size;
    }
    const uint64_t dataAddr = reinterpret_cast<uint64_t>(&g_dlsMem);
    if (DmQueryInfo(dataAddr, mi) == 0) {
        dataBase = mi.address;
        dataSize = mi.size;
    }
    if (codeBase && dataBase) {
        g_dlsMem.ownSpanLo = codeBase < dataBase ? codeBase : dataBase;
        const uint64_t ce = codeBase + codeSize;
        const uint64_t de = dataBase + dataSize;
        g_dlsMem.ownSpanHi = ce > de ? ce : de;
    }
}
void DmDecideDispositions() {
    const uint64_t mainLo = g_dlsMem.mainBase;
    const uint64_t mainHi = g_dlsMem.mainBase + kMainImageSpan;
    bool gOpen = false;
    uint64_t gStart = 0, gEnd = 0;
    for (int i = 0; i < g_dmRegionCount; ++i) {
        DmRegionRec& r = g_dmRegions[i];
        const uint64_t rend = r.base + r.size;
        const bool inMain = g_dlsMem.mainBase && r.base < mainHi &&
                            rend > mainLo;
        const bool inOwn = g_dlsMem.ownSpanHi &&
                           r.base < g_dlsMem.ownSpanHi &&
                           rend > g_dlsMem.ownSpanLo;
        int disp;
        if (inMain) {
            // allowlisted FIRST (its regions are game data even
            // though main is itself a module image)
            gOpen = false;
            disp = (r.perm & 1) ? kDmDispScan : kDmDispUnread;
        } else if (inOwn) {
            gOpen = false;
            disp = kDmDispOwn;
        } else if (gOpen && r.base == gEnd &&
                   rend - gStart <= kDmGroupSpanMax &&
                   DmFollowerShape(r)) {
            // bounded follower: exact address adjacency, the
            // 32 MiB group-span cap, and the segment/gap shape
            disp = kDmDispModule;
            gEnd = rend;
        } else {
            gOpen = false;
            if (!(r.perm & 1)) {
                disp = kDmDispUnread;
            } else {
                MemInfo info{};
                info.address = r.base;
                info.size = r.size;
                info.type = r.type;
                info.permission = r.perm;
                bool viaMod0 = false;
                if (!DmIsModuleStart(info, viaMod0)) {
                    disp = kDmDispScan;
                } else {
                    disp = kDmDispModule;
                    gOpen = true;
                    gStart = r.base;
                    gEnd = rend;
                }
            }
        }
        r.disp = disp;
    }
}
// Scan-order bias (§7): the walk's coverage is unchanged —
// every Scan-disposition region is still scanned before the
// scan can end not-found — but the ORDER is evidence-weighted
// so the likely home goes first:
//   class 0: type-5 (heap) Scan regions. Every table copy in
//     every capture lives in one (run 6.1 §5k: the canonical
//     nine and both secondary copies; runs 3–5 and 9 agree),
//     and the heap is ~96% of the scannable bytes — in raw
//     address order the scan wades through everything below
//     the arena before it reaches the table's neighborhood.
//   class 1: the main image's Scan regions (game data, but in
//     run 6.1 its data segment produced only the known
//     0xdb6db6db weak family, never a strong; the table is
//     allocated at carcols load, not stored in the image).
//   class 2: every other Scan region (small leftovers).
//   class 3: non-Scan regions (skipped by the executor anyway).
// Address order is preserved WITHIN each class, so the
// matcher's cross-region streaming is untouched exactly where
// it matters: a signature straddling two adjacent heap VMAs
// still streams, because the heap class stays contiguous and
// ordered. Only cross-class adjacency is given up — a settings
// block straddling the image/heap boundary is not a physical
// possibility (different mapping families; §5k places every
// block wholly in the heap).
int32_t DmScanClass(const DmRegionRec& r) {
    if (r.disp != kDmDispScan) return 3;
    if ((r.type & 0xff) == 5) return 0;
    const uint64_t mainLo = g_dlsMem.mainBase;
    if (mainLo && r.base < mainLo + kMainImageSpan &&
        r.base + r.size > mainLo)
        return 1;
    return 2;
}
void DmBiasScanOrder() {
    int32_t w = 0;
    for (int32_t cls = 0; cls < 4; ++cls) {
        for (int32_t i = w; i < g_dmRegionCount; ++i) {
            if (DmScanClass(g_dmRegions[i]) != cls) continue;
            const DmRegionRec t = g_dmRegions[i];
            for (int32_t j = i; j > w; --j)
                g_dmRegions[j] = g_dmRegions[j - 1];
            g_dmRegions[w++] = t;
        }
    }
}
void DmCollectFinish() {
    // insertion sort by base (the walk is nearly ordered; the
    // sort makes the guarantee structural, not empirical)
    for (int i = 1; i < g_dmRegionCount; ++i) {
        const DmRegionRec t = g_dmRegions[i];
        int j = i - 1;
        while (j >= 0 && g_dmRegions[j].base > t.base) {
            g_dmRegions[j + 1] = g_dmRegions[j];
            --j;
        }
        g_dmRegions[j + 1] = t;
    }
    // dedupe / overlap handling: a region fully covered by its
    // predecessor is dropped; a partially covered one is clamped
    // to its uncovered tail — no byte is ever silently
    // double-counted or silently unaccounted.
    int w = 0;
    uint64_t keptEnd = 0;
    for (int i = 0; i < g_dmRegionCount; ++i) {
        const DmRegionRec r = g_dmRegions[i];
        if (i > 0 && r.base < keptEnd) {
            if (r.base + r.size <= keptEnd) continue;
            DmRegionRec tail = r;
            tail.size = (r.base + r.size) - keptEnd;
            tail.base = keptEnd;
            g_dmRegions[w++] = tail;
            keptEnd = tail.base + tail.size;
            continue;
        }
        g_dmRegions[w++] = r;
        keptEnd = r.base + r.size;
    }
    g_dmRegionCount = w;
    DmComputeOwnAnchors();
    DmDecideDispositions();
    DmBiasScanOrder();
    g_dlsMem.phase = 2;
}

// ---------- stream matcher (F2 form only, full-20 validation) ----------
// The matcher is a STREAM consumer: its ring state carries across
// chunk boundaries and across exactly-adjacent regions, so a
// signature straddling a VMA boundary cannot be missed. Only the
// F2 form is kept from the probe: 20 EmergencyLight records at
// 0x48 stride with the setting's colors at record +0x38. (F1's
// contiguous form and F3's header shape were probe instruments;
// the contract's validation is the full-20 F2 run + the verify
// gate at write time.)
constexpr uint64_t kDmChunkSize = 0x10000;
constexpr int kDmRingWords = 512;  // 0x800 B of stream history
constexpr uint64_t kDmRingMask = kDmRingWords - 1;
uint8_t g_dmChunk[kDmChunkSize];
uint32_t g_dmRingWord[kDmRingWords];
uint64_t g_dmRingAddr[kDmRingWords];
uint32_t g_dmRingEpoch[kDmRingWords];
uint64_t g_dmStreamNext = 0;  // expected next feed address; 0 = broken
uint32_t g_dmEpoch = 1;
int32_t g_dmCurRegionIdx = -1;
// F2 throttle: last reported implied array base per (setting,
// order), with the stream address until which it stays muted.
uint64_t g_dmF2MuteBase[kSigSettings][2];
int32_t g_dmF2MuteLen[kSigSettings][2];
uint64_t g_dmF2MuteUntil[kSigSettings][2];

bool DmRingGet(uint64_t addr, uint32_t& out) {
    const uint32_t ri = uint32_t((addr >> 2) & kDmRingMask);
    if (g_dmRingAddr[ri] != addr || g_dmRingEpoch[ri] != g_dmEpoch)
        return false;
    out = g_dmRingWord[ri];
    return true;
}
void DmStreamBreak() {
    ++g_dmEpoch;
    g_dmStreamNext = 0;
}
// F2: strided runs ENDING at the current word. For each (setting,
// order), find the longest run of strided color words whose last
// entry is the current word at some index e >= 3; a run of the
// full 20 IS a settings block's light array (NoteFoundBlock).
void DmEvalF2(uint64_t addr, uint32_t mw) {
    for (int s = 0; s < kSigSettings; ++s) {
        for (int o = 0; o < 2; ++o) {
            int bestLen = 0, bestE = -1;
            for (int e = kSigLights - 1; e >= 3; --e) {
                if (SigColor(s, e, o) != mw) continue;
                int len = 1;
                for (int j = 1; j <= e; ++j) {
                    uint32_t prev = 0;
                    if (!DmRingGet(addr - uint64_t(j) * kDmRecordSize,
                                   prev))
                        break;
                    if ((prev & 0xFFFFFFu) != SigColor(s, e - j, o))
                        break;
                    ++len;
                }
                if (len > bestLen) { bestLen = len; bestE = e; }
            }
            if (bestLen < kSigLights) continue;
            const int32_t firstIdx = bestE - bestLen + 1;
            const uint64_t firstColor =
                addr - uint64_t(bestLen - 1) * kDmRecordSize;
            const uint64_t arrayBase =
                firstColor - uint64_t(firstIdx) * kDmRecordSize - 0x38;
            // throttle: the same implied array seen from a later
            // end position within the mute window = the same
            // object — don't record it twice.
            if (addr <= g_dmF2MuteUntil[s][o] &&
                arrayBase == g_dmF2MuteBase[s][o] &&
                bestLen <= g_dmF2MuteLen[s][o])
                continue;
            g_dmF2MuteBase[s][o] = arrayBase;
            g_dmF2MuteLen[s][o] = bestLen;
            g_dmF2MuteUntil[s][o] = addr + 0x10000;
            DmNoteFoundBlock(firstColor, arrayBase, kSigIds[s], o,
                             g_dmCurRegionIdx);
        }
    }
}
// Feed one word of the stream. `addr` is its absolute address.
void DmFeedWord(uint64_t addr, uint32_t w) {
    const uint32_t ri = uint32_t((addr >> 2) & kDmRingMask);
    g_dmRingWord[ri] = w;
    g_dmRingAddr[ri] = addr;
    g_dmRingEpoch[ri] = g_dmEpoch;
    const uint32_t mw = w & 0xFFFFFFu;
    if (ColorKnownAny(mw)) {
        // Cheap pre-filter (§7): the full matcher only ever acts
        // on a run of >= 4 strided colors ending at this word
        // (DmEvalF2 evaluates end indices >= 3 and reports only
        // full-20 runs, which also own the mute bookkeeping), so
        // the three strided predecessors must be fleet colors
        // too. An isolated color word — a pointer, a pixel, a
        // bitfield fragment — now costs three ring reads instead
        // of the 9-setting x 2-order search. The gate is a pure
        // necessary condition: it can never suppress a run the
        // matcher would have reported.
        uint32_t p = 0;
        if (DmRingGet(addr - kDmRecordSize, p) &&
            ColorKnownAny(p & 0xFFFFFFu) &&
            DmRingGet(addr - 2 * kDmRecordSize, p) &&
            ColorKnownAny(p & 0xFFFFFFu) &&
            DmRingGet(addr - 3 * kDmRecordSize, p) &&
            ColorKnownAny(p & 0xFFFFFFu))
            DmEvalF2(addr, mw);
    }
    g_dmStreamNext = addr + 4;
}

// ---------- scan execution (sliced probe ExecuteScan) ------------------
// The one finisher for both endings: the full map walked (the
// probe's ending, early=false) or the early exit's inline proof
// (early=true, called from DmNoteFoundBlock inside the feed).
// Publishes the stations.txt snapshot either way, so the boot
// carries its own numbers (ms=, early=, rej=).
void DmFinishScan(bool early) {
    DlsMemState& m = g_dlsMem;
    DmStreamBreak();
    m.phase = 3;
    m.finished = true;
    m.found = g_dmBlockCount > 0;
    if (m.found) {
        m.anchorId = g_dmBlocks[0].settingId;
        m.anchorBlock = g_dmBlocks[0].block;
    }
    m.scanEarly = early;
    m.scanMs = m.locateStartMs >= 0
                   ? MISC::GET_GAME_TIMER() - m.locateStartMs
                   : -1;
    g_dlsScanLog.state = m.found ? 1 : 2;
    g_dlsScanLog.ms = m.scanMs;
    g_dlsScanLog.early = early ? 1 : 0;
    g_dlsScanLog.blocks = g_dmBlockCount;
    g_dlsScanLog.anchorId = m.anchorId;
    g_dlsScanLog.rejects = m.scanRejects;
    g_stationLogDirty = true;
    m.diagDirty = true;
}
// Per call: feed chunks until the tick's time box (~2 ms of game
// time past a 4-chunk minimum, 64 chunks hard cap) is spent. All
// matcher state persists between calls, so slicing is invisible
// to the scan itself. The loops also watch the phase: the early
// exit finishes the scan from inside a feed, and the step then
// unwinds without touching another chunk.
void DmScanStep() {
    DlsMemState& m = g_dlsMem;
    const int32_t t0 = MISC::GET_GAME_TIMER();
    int32_t chunks = 0;
    while (m.phase == 2 && m.scanIdx < g_dmRegionCount) {
        DmRegionRec& r = g_dmRegions[m.scanIdx];
        if (!m.regionOpen) {
            ++m.regionsDone;
            if (r.disp != kDmDispScan) {
                DmStreamBreak();
                ++m.scanIdx;
                continue;
            }
            g_dmCurRegionIdx = m.scanIdx;
            m.scanPos = r.base;
            m.regionOpen = true;
            ++m.regionsScanned;
        }
        const uint64_t end = r.base + r.size;
        bool quota = false;
        while (m.phase == 2 && m.scanPos < end) {
            uint64_t n = end - m.scanPos;
            if (n > kDmChunkSize) n = kDmChunkSize;
            if (!DmQueryRange(m.scanPos, n, false)) {
                // region shrank/unmapped mid-scan: abandon this
                // chunk (counted, never chased), break the stream
                ++m.chunksAbandoned;
                DmStreamBreak();
                m.scanPos += n;
                continue;
            }
            const uint8_t* srcp =
                reinterpret_cast<const uint8_t*>(m.scanPos);
            for (uint64_t i = 0; i < n; ++i) g_dmChunk[i] = srcp[i];
            if (m.scanPos != g_dmStreamNext) DmStreamBreak();
            const uint32_t* words =
                reinterpret_cast<const uint32_t*>(g_dmChunk);
            for (uint64_t off = 0; off + 4 <= n; off += 4) {
                if (m.phase != 2) break; // the early exit landed
                DmFeedWord(m.scanPos + off, words[off >> 2]);
            }
            m.bytesScanned += n;
            m.scanPos += n;
            ++chunks;
            if (chunks >= 64 ||
                (chunks >= 4 && MISC::GET_GAME_TIMER() - t0 >= 2)) {
                quota = true;
                break;
            }
        }
        if (quota) return;
        if (m.phase != 2) return; // finished by the early exit
        m.regionOpen = false;
        ++m.scanIdx;
    }
    DmFinishScan(false);
}

// ---------- table access: locate, verify, snapshot ----------------------
// The canonical-cluster pick (BLOCKPICK, 2026-11-16), factored
// pure over the recorded candidates so the host suite pins it.
// Two candidates belong to one cluster iff they are pitch-
// consistent — block - id * 0x5E8 (the table-origin key) equal —
// i.e. they sit in one contiguous run of blocks at the table's
// own pitch. Clusters are preferred in this order:
//   1. heap clusters (every candidate's region is type 5): the
//      live table is a heap allocation in every capture on
//      record (runs 8/10: the nine blocks in one type-5 region
//      at exact pitch, the run-10 write test rendering from
//      it); a mapped resource image is a separate mapping,
//      not the heap.
//   2. the cluster holding the most distinct fleet ids: the
//      live table is the complete run; fragments and lone
//      staging copies hold fewer settings and must never
//      shadow it for an id they happen to share.
//   3. the earliest-recorded cluster (the standing tie-break;
//      §7.3's residual exposure — a second COMPLETE heap run
//      crossed first — is the case no content check can
//      arbitrate, and it keeps the standing outcome).
// Within the chosen cluster the standing rule applies
// verbatim: order 0 (RGB) first, then any order, first
// recorded first. Clusters are tried in preference order
// until one carries wantId. Returns the chosen candidate's
// index, or -1 when no candidate carries wantId (the caller
// then derives by pitch, as before). With a single recorded
// run — the common case — this reduces exactly to the
// standing first-recorded order-0 rule.
int32_t DlsPickBlockIndex(const uint64_t* blocks, const int32_t* ids,
                          const int32_t* orders, const int32_t* heap,
                          int32_t count, int32_t wantId) {
    if (count > 64) count = 64;
    if (count <= 0) return -1;
    // one row per distinct cluster origin
    uint64_t cOrigin[64];
    int32_t cHeap[64], cIds[64], cFirst[64];
    int32_t nCl = 0;
    for (int i = 0; i < count; ++i) {
        const uint64_t origin =
            blocks[i] - uint64_t(ids[i]) * kDmSettingBlockSize;
        int32_t c = -1;
        for (int k = 0; k < nCl; ++k)
            if (cOrigin[k] == origin) { c = k; break; }
        if (c < 0) {
            c = nCl++;
            cOrigin[c] = origin;
            cHeap[c] = 1;
            cIds[c] = 0;
            cFirst[c] = i;
        }
        if (!heap[i]) cHeap[c] = 0;
        bool dup = false;
        for (int j = 0; j < i; ++j)
            if (ids[j] == ids[i] &&
                blocks[j] - uint64_t(ids[j]) * kDmSettingBlockSize ==
                    origin) {
                dup = true;
                break;
            }
        if (!dup) ++cIds[c];
    }
    // preference order over clusters: heap first, then most
    // distinct ids, then earliest first record
    int32_t rank[64];
    for (int k = 0; k < nCl; ++k) rank[k] = k;
    for (int a = 0; a < nCl; ++a)
        for (int b = a + 1; b < nCl; ++b) {
            const int32_t x = rank[a], y = rank[b];
            const bool yFirst =
                cHeap[y] > cHeap[x] ||
                (cHeap[y] == cHeap[x] && cIds[y] > cIds[x]) ||
                (cHeap[y] == cHeap[x] && cIds[y] == cIds[x] &&
                 cFirst[y] < cFirst[x]);
            if (yFirst) {
                rank[a] = y;
                rank[b] = x;
            }
        }
    for (int r = 0; r < nCl; ++r) {
        const uint64_t origin = cOrigin[rank[r]];
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < count; ++i) {
                if (ids[i] != wantId) continue;
                if (blocks[i] - uint64_t(ids[i]) *
                                    kDmSettingBlockSize != origin)
                    continue;
                if (pass == 0 && orders[i] != 0) continue;
                return i;
            }
    }
    return -1;
}
// The target id's block from the scan's found-blocks list: the
// canonical cluster's candidate for the id (DlsPickBlockIndex).
// If this boot's scan saw the table but not this id's block,
// the block is derived by the 0x5E8 pitch from the nearest
// found block (the table is contiguous, ascending ids, §5k);
// the verification gate below is what makes a derived address
// safe to write to.
uint64_t DlsMemBlockFor(int32_t id) {
    if (SettingIndexOfId(uint32_t(id)) < 0) return 0;
    {
        uint64_t blocks[kDmMaxFoundBlocks] = {};
        int32_t ids[kDmMaxFoundBlocks] = {};
        int32_t orders[kDmMaxFoundBlocks] = {};
        int32_t heap[kDmMaxFoundBlocks] = {};
        for (int i = 0; i < g_dmBlockCount; ++i) {
            const DmFoundBlock& fb = g_dmBlocks[i];
            blocks[i] = fb.block;
            ids[i] = fb.settingId;
            orders[i] = fb.order;
            heap[i] = fb.regionIdx >= 0 &&
                              fb.regionIdx < g_dmRegionCount &&
                              (g_dmRegions[fb.regionIdx].type & 0xff) ==
                                  5
                          ? 1
                          : 0;
        }
        const int32_t pick = DlsPickBlockIndex(blocks, ids, orders,
                                               heap, g_dmBlockCount,
                                               id);
        if (pick >= 0) return g_dmBlocks[pick].block;
    }
    int best = -1;
    int bestDist = 1 << 29;
    for (int i = 0; i < g_dmBlockCount; ++i) {
        int d = id - g_dmBlocks[i].settingId;
        if (d < 0) d = -d;
        if (d < bestDist) { bestDist = d; best = i; }
    }
    if (best < 0) return 0;
    const DmFoundBlock& fb = g_dmBlocks[best];
    const int64_t delta =
        int64_t(id - fb.settingId) * int64_t(kDmSettingBlockSize);
    if (delta < 0 && uint64_t(-delta) >= fb.block) return 0;
    const uint64_t addr = fb.block + uint64_t(delta);
    return addr ? addr : 0;
}
// The §6 check, buffered form: read the block into the caller's
// buffer and check EVERYTHING — header count == 20, header id ==
// the setting id, and all 20 stored color words == 0xFF000000 |
// the embedded carcols color, byte-exact. The header word at
// +0x2C (kDmRateOff) is the per-setting sequencer rate — 220 on
// settings 1/7/13 only (id 2 is 200, id 3 is 160, ...; run 6.1
// captures) — and is NOT checked: an earlier == 220 gate,
// generalized from Stanier-only probing, rejected every other id
// on first write. This one implementation serves both callers:
// the pre-write gate (DlsMemVerifyBlock, snapshot buffer — on
// success the buffer holds the block's original bytes, the
// restore source) and the early exit's inline proof
// (DmValidateTableAt, readback scratch).
bool DmCheckBlock(int32_t id, uint64_t block, uint32_t* buf) {
    if (!block ||
        !DmReadBytes(block, kDmSettingBlockSize,
                     reinterpret_cast<uint8_t*>(buf)))
        return false;
    const uint8_t* b = reinterpret_cast<const uint8_t*>(buf);
    if (DmBufU32(b, 0x00) != 20) return false;
    if (DmBufU32(b, 0x0c) != uint32_t(id)) return false;
    const int s = SettingIndexOfId(uint32_t(id));
    if (s < 0) return false;
    for (int i = 0; i < kSigLights; ++i) {
        const uint32_t stored = DmBufU32(
            b, 0x48 + uint64_t(i) * kDmRecordSize + kDmColorOff);
        const uint32_t want = 0xFF000000u | SigColor(s, i, 0);
        if (stored != want) return false;
    }
    return true;
}
// The §6 pre-write gate: the check above, into the snapshot
// buffer — no write to an id is contemplated before this
// passes for that id's block, derived blocks included.
bool DlsMemVerifyBlock(int32_t id, uint64_t block) {
    return DmCheckBlock(id, block, g_dlsMemSnap);
}
// Write the snapshot back over the block and prove it by full
// readback comparison. One validated span, then word stores.
bool DlsMemWriteSnapshotBack(uint64_t block) {
    if (!block || !DmQueryRange(block, kDmSettingBlockSize, true))
        return false;
    volatile uint32_t* dst =
        reinterpret_cast<volatile uint32_t*>(block);
    for (uint64_t i = 0; i < kDmSettingBlockSize / 4; ++i)
        dst[i] = g_dlsMemSnap[i];
    __asm__ volatile("" ::: "memory");
    if (!DmReadBytes(block, kDmSettingBlockSize,
                     reinterpret_cast<uint8_t*>(g_dlsMemReadback)))
        return false;
    for (uint64_t i = 0; i < kDmSettingBlockSize / 4; ++i)
        if (g_dlsMemReadback[i] != g_dlsMemSnap[i]) return false;
    return true;
}
void DlsMemRestoreApplied() {
    DlsMemState& m = g_dlsMem;
    if (!m.apWritten) return;
    bool ok = false;
    if (m.apBlock && g_dlsMemSnapValid && g_dlsMemSnapId == m.apPhysId)
        ok = DlsMemWriteSnapshotBack(m.apBlock);
    if (ok)
        ++m.restores;
    else
        m.restoreFailed = true;  // sticky: the self-test row shows it
    m.apWritten = false;
    m.diagDirty = true;
}

// ---------- render binding: physical id resolution -----------------------
// HARDWARE-CONVICTED FACT (bind probe 495606bf, 2026-11-16;
// BIND-PROBE-REPORT.md, RENDER-BINDING-INVESTIGATION.md §6):
// the renderer subscripts m_Sirens with the index stored on
// the car's model info, and in this port fbi/fbi2's model info
// stores index 1 while their carcols id is 12 — the game
// renders both FIB cars from m_Sirens[1], so writes keyed by
// the carcols id landed in a block no FIB car ever reads.
// Controls (sheriff2 id 1, police id 13) read index == id.
// The engine therefore keys the PHYSICAL block — the §6
// verify, the snapshot/restore content, the per-id verify
// latch, the white-lamp rule, the applied block — by the
// vehicle's RESOLVED index, while config selection and the
// desire bookkeeping stay keyed by the carcols id exactly as
// before. For every car whose stored index == its id (the
// whole fleet except fbi/fbi2, per all evidence) the
// resolution is the identity and the writes are byte-
// identical to the pre-fix engine.
//
// The read chain, every leg guarded by DmReadable and the
// next pointer never dereferenced unresolved (the bind
// probe's proven path):
//   vehicle handle -> object pointer (DlsPinResolveVeh, the
//   pin section's guid-pool resolver, defined below);
//   object + 0x20 -> the CModelInfo (DLS-MEMORY.md §5k: the
//   veh+0x20 target, tgt-0020 in the run 3-5 captures);
//   model info + 0x18 must equal the vehicle's model hash
//   (fwArchetype's m_modelName hash — the run-3 anchor that
//   identified tgt-0020) or the chain is refused;
//   model info + 0x53B -> m_sirenSettings, the stored INDEX.
// The 0x53B offset is computed from the dev_ng layout
// (fwArchetype 0x70 with the name hash at +0x18, CBaseModelInfo
// CompileTimeAssertSize 112/176 reproduced exactly, then
// CVehicleModelInfo's member walk) and PROVEN on the run 3-5
// captures (police reads light=1 / siren=13 at +0x53A/+0x53B,
// three independent boots) and on the 495606bf hardware rows.
// Self-check: the vehicle's own model must resolve (via
// VehicleModelKey -> DlsSettingIdForModel) to the config id
// being applied, else the read records na — a stale or
// foreign vehicle can never produce a wrong index.
uint64_t DlsPinResolveVeh(uint32_t guid);
uint64_t DlsPinReadU64(uint64_t addr);
uint8_t DlsPinReadU8(uint64_t addr);
constexpr uint64_t kBindVehModelInfoOff = 0x20;
constexpr uint64_t kBindMiNameHashOff = 0x18;
constexpr uint64_t kBindMiSirenOff = 0x53B;
// The pure resolution mapping (host-suite pinned): the
// physical id an apply for configId uses, given the stored
// index read (-1 = the chain refused). The stored index
// rules only when it names a setting the engine can verify
// (a signature in the table); anything else — a refused
// read, a zero, an id outside the table — falls back to the
// carcols id, which is exactly the pre-fix behaviour.
int32_t DlsResolvePhysId(int32_t configId, int32_t storedIndex) {
    if (storedIndex > 0 && storedIndex < 16 &&
        SettingIndexOfId(uint32_t(storedIndex)) >= 0)
        return storedIndex;
    return configId;
}
// The model key (or hash, when the model has no key) into
// the caller's buffer, for the bind row. Always terminated.
void DlsBindVehName(Vehicle veh, char* out, int32_t cap) {
    if (cap > 0) out[0] = '\0';
    if (!veh || cap <= 0) return;
    const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    const char* key = VehicleModelKey(model);
    StrBuf field;
    if (key) {
        field.Add(key);
    } else {
        field.Hex(model);
    }
    int i = 0;
    while (field.buf[i] && i < cap - 1) {
        out[i] = field.buf[i];
        ++i;
    }
    out[i] = '\0';
}
// Read the applied vehicle's stored siren index. Returns
// the index (>= 0), or -1 when any leg of the chain
// refuses. vehName receives the model key/hash either way.
int32_t DlsReadStoredSirenIndex(int32_t configId, Vehicle veh,
                                char* vehName, int32_t vehNameCap) {
    DlsBindVehName(veh, vehName, vehNameCap);
    if (!veh) return -1;
    const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(veh));
    const char* key = VehicleModelKey(model);
    if (!key || DlsSettingIdForModel(key) != configId) return -1;
    const uint64_t vehPtr = DlsPinResolveVeh(uint32_t(veh));
    if (!vehPtr || !DmReadable(vehPtr + kBindVehModelInfoOff, 8))
        return -1;
    const uint64_t mi = DlsPinReadU64(vehPtr + kBindVehModelInfoOff);
    if (!mi || !DmReadable(mi + kBindMiNameHashOff, 4) ||
        DmReadU32(mi + kBindMiNameHashOff) != model ||
        !DmReadable(mi + kBindMiSirenOff, 1))
        return -1;
    return DlsPinReadU8(mi + kBindMiSirenOff);
}
// Per-config-id resolution cache: a clean resolution (the
// stored index ruled) is model-info data, fixed at load,
// and is kept for the boot; a fallback is NOT cached — the
// next apply for the id reads again, so a transient refusal
// can never pin the fallback.
int32_t g_dlsPhysIdCache[16] = {};
int32_t g_dlsPhysIndexCache[16] = {};
// Resolve the binding for one apply of configId on veh:
// returns the physical id; indexOut receives the stored
// index the decision rests on (-1 when it fell back),
// fbOut whether the carcols id ruled (fallback), vehName
// the model key/hash for the bind row.
int32_t DlsResolveBinding(int32_t configId, Vehicle veh,
                          int32_t* indexOut, bool* fbOut,
                          char* vehName, int32_t vehNameCap) {
    if (configId > 0 && configId < 16 && g_dlsPhysIdCache[configId]) {
        *indexOut = g_dlsPhysIndexCache[configId];
        *fbOut = false;
        DlsBindVehName(veh, vehName, vehNameCap);
        return g_dlsPhysIdCache[configId];
    }
    const int32_t index =
        DlsReadStoredSirenIndex(configId, veh, vehName, vehNameCap);
    const int32_t phys = DlsResolvePhysId(configId, index);
    // fb mirrors the mapping's own condition: the carcols id
    // ruled whenever the stored index did not.
    const bool fb = !(index > 0 && index < 16 &&
                      SettingIndexOfId(uint32_t(index)) >= 0);
    *indexOut = index;
    *fbOut = fb;
    if (!fb && configId > 0 && configId < 16) {
        g_dlsPhysIdCache[configId] = phys;
        g_dlsPhysIndexCache[configId] = index;
    }
    return phys;
}

// ---------- bind rows (the fix's receipt) ---------------------------------
// One persistent row per config id per boot, recorded on
// the successful applies DlsMemSync drives: the binding the
// engine actually used — config id, vehicle, the stored
// index read, the physical id and the block the writes went
// to, and fb=1 when the carcols id ruled by fallback. Rows
// live in globals and are reprinted on every stations
// write (duty.cpp's LogDlsScan, the "DLS bind:" section) —
// NOT a ring: the probe ring this page replaces scrolled
// evidence away before upload once already. A later apply
// for the same id rewrites its row in place (the order is
// first-record order), so the row always shows the binding
// of the latest apply.
struct DlsBindRow {
    bool done = false;
    char line[192] = {};
};
DlsBindRow g_dlsBindRows[16];
int32_t g_dlsBindOrder[16];
int32_t g_dlsBindCount = 0;
int32_t DlsBindLogCount() { return g_dlsBindCount; }
const char* DlsBindLogLine(int32_t i) {
    if (i < 0 || i >= g_dlsBindCount) return "";
    return g_dlsBindRows[g_dlsBindOrder[i]].line;
}
void DlsBindRecord(int32_t configId, const char* vehName,
                   int32_t index, int32_t physId, uint64_t physBlk,
                   bool fb) {
    if (configId <= 0 || configId >= 16) return;
    DlsBindRow& row = g_dlsBindRows[configId];
    StrBuf line;
    line.Add("bind id=");
    line.Num(configId);
    line.Add(" veh=");
    line.Add(vehName && vehName[0] ? vehName : "?");
    line.Add(" index=");
    if (index >= 0) line.Num(index); else line.Add("na");
    line.Add(" phys=");
    line.Num(physId);
    line.Add(" blk=");
    if (physBlk) line.Hex64(physBlk); else line.Add("na");
    line.Add(" fb=");
    line.Num(fb ? 1 : 0);
    int i = 0;
    while (line.buf[i] && i < int(sizeof(row.line)) - 1) {
        row.line[i] = line.buf[i];
        ++i;
    }
    row.line[i] = '\0';
    if (!row.done) {
        row.done = true;
        g_dlsBindOrder[g_dlsBindCount++] = configId;
    }
    g_stationLogDirty = true;
}

// ---------- stage application -------------------------------------------
// Parser word -> FlashSeq word: the config's char i is the state at
// step i; the table's bit (31 - i) is the state at step i (runs
// 3-10), so the FlashSeq word is the parser word bit-reversed.
// (0x55555555 as a parser word is the alternating pattern starting
// ON at step 0.)
uint32_t DlsBitReverse32(uint32_t w) {
    w = ((w & 0x55555555u) << 1) | ((w >> 1) & 0x55555555u);
    w = ((w & 0x33333333u) << 2) | ((w >> 2) & 0x33333333u);
    w = ((w & 0x0F0F0F0Fu) << 4) | ((w >> 4) & 0x0F0F0F0Fu);
    w = ((w & 0x00FF00FFu) << 8) | ((w >> 8) & 0x00FF00FFu);
    return (w << 16) | (w >> 16);
}
// White lamps are never written — THE COLOR RULE (generalized
// 2026-10-19 from the 2026-10-18 headlight regression fix; full
// census + write matrix in PHASE2-DLS-MEMORY.md). The original
// fix identified the rule's first instance by hand: in settings
// 2 (police3) and 12 (fbi/fbi2), ids 10 and 11 are the WHITE pair
// — stock FlashSeq 55555555 / AAAAAAAA, a complementary
// alternating pair (run 6.1 stock captures), and the lamps the
// low-beam circuit shares on those models: writing them — 0
// (dark) for every mode that does not name them — pinned the low
// beam dark for as long as a stage was applied, while the
// separate high-beam circuit kept answering ("Now only high
// beam"). Those two (setting, id) pairs were hardcoded, and the
// rule was never generalized — but the fleet table holds more
// white lamps: setting 5 (policet/policeold1) is white at ids 4
// and 9-20, setting 6 (policeb) at 15-20, setting 8
// (policeold2) at 9-20. The run 6.1 captures acquit the tails
// (5: 9-20, 6: 15-20, 8: 9-20 are stock-dark padding, FlashSeq
// 0), but setting 5's id 4 is a LIVE white lamp — stock
// FlashSeq FFFFFFFF, steadily on in the stock show — and the
// generated choreography rewrote it at every stage (0 at stage
// 1, the wig-wag word at stage 2): the engine driving a white
// lamp the data cannot acquit, against the headlight
// independence rule (StarkillerVv, 2026-10-18). So the test is
// now the data itself: a lamp whose STOCK color — the very
// words DmCheckBlock verifies byte-exact before any write to
// the id is contemplated — is white (FFFFFF) is never written,
// in any setting, by any config source (embedded, SD, extra
// all apply through this one loop). The 2/12 pair is exactly
// the subset where the color is FFFFFF at ids 10/11, so the
// proven protection is preserved by construction. Settings
// 1/4/7/13 carry no white lamps; nothing changes there. A
// setting whose colors cannot be identified never reaches
// this test with a write pending (the verify gate latches it
// failed first); the s < 0 arm is defense in depth only — a
// skipped write can darken a stage look, never touch a lamp
// wrongly. (The header's tail sequencer words, +0x38/+0x3C, are a
// separate channel from these per-lamp records: the engine writes
// them only for a stage's explicit tails state (LIVELIGHTS-STAGE-
// PREP §5); Auto leaves the stock words standing, exactly as this
// rule leaves the white lamps.)
// 2026-11-16 amendment (the §6.5 full-record fix): the rule's
// one exception lives in DlsColorRuleSkipsLamp (beside
// DlsMemApplyMode) — a DECLARED stage that authors a colour for
// a white lamp writes that lamp's FULL composed record, so the
// lamp runs its authored group's pattern instead of keeping
// the stock pattern under an authored colour (the colour-only
// form shipped 2026-11-14 left fbi/fbi2 Stage 1's rear lamp 11
// amber but flashing the stock setting-12 pattern while lamps
// 12/13/14 ran the config's alternation — hardware verdict
// 2026-11-16). The protection proven above is unchanged for
// every white lamp a stage does NOT author a colour for: no
// word of its record is written, in any setting, by any
// config source — the headlight-shared lamps included.
bool DlsMemIsWhiteLamp(int32_t settingId, int32_t lightIdx) {
    const int s = SettingIndexOfId(uint32_t(settingId));
    if (s < 0) return true;
    return SigColor(s, lightIdx, 0) == 0xFFFFFFu;
}
// ----- stage compose (the words a stage writes; pure) ----------------
// The Livelights v22 fields compose exactly like the header words
// below have always composed: deterministically, on every apply —
// the stage's authored value when it carries one, otherwise the
// stock word out of the snapshot — so a stage switch needs no
// restore-first and leaves no residue of the previous stage, and
// the snapshot restore on release returns everything to stock.
// These helpers are the whole compose: DlsMemApplyMode writes
// what they compute, and the boot self-test composes the final
// configs against a stock image through the same code.
// The phase word for a hundredths value: the f32 product
// hundredths * 0.01f, computed here and nowhere else (the
// editor's rule — its fixture asserts these exact bits).
uint32_t DlsPhaseWordForHundredths(int32_t h) {
    return FloatBits(float(h) * 0.01f);
}
// The editor's proven brightness scaling (its EdScaleColorWord,
// hardware-proven 2026-10-22): RGB channels scaled by a
// multiplier in hundredths (100 = identity), per channel
// (v*h + 50) / 100 clamped to 255; the ALPHA byte is never
// touched, so the hue is preserved and only the brightness moves.
uint32_t DlsScaleColorWord(uint32_t color, int32_t hundredths) {
    uint32_t out = color & 0xFF000000u;
    for (int32_t ch = 0; ch < 3; ++ch) {
        const int32_t shift = 16 - 8 * ch;  // R, G, B
        const int32_t v = int32_t((color >> shift) & 0xFFu);
        int32_t s = (v * hundredths + 50) / 100;
        if (s > 255) s = 255;
        out |= uint32_t(s) << shift;
    }
    return out;
}
// The header clock word a stage writes at +0x2C: the stage's
// boost wins over its bpm=, which wins over the stock word.
uint32_t DlsStageRateWord(const DlsMode& mode, uint32_t snapRate) {
    if (mode.boost) return 3520u;
    if (mode.bpm > 0) return uint32_t(mode.bpm);
    return snapRate;
}
// The four head/tail header words a stage writes (+0x30 LH,
// +0x34 RH, +0x38 LT, +0x3C RT), mirroring the editor's
// head/tail compose exactly (EdHeadTailModeForWord /
// EdComposeHeadTailWord): an EXPLICIT item composes its word —
// sequence 0 = Off (raw 0), all-ones = On (raw all-ones), any
// other = Pattern (raw = the parser-convention word
// bit-reversed) — which one rule covers: raw =
// DlsBitReverse32(item.seq), since 0 and all-ones are
// bit-reverse fixed points. An ABSENT channel composes the
// snapshot's stock word (Auto — never authored, never written
// beyond the snapshot word). Tails precedence (his order):
// an explicit tail item wins over the interim tails=
// attribute; tails= applies only when NO tail items are
// present in the mode (then both tail words take its Off/On).
void DlsComposeHeadTailWords(const DlsMode& mode,
                             const uint32_t* snap, uint32_t out[4]) {
    static constexpr uint32_t kOffs[4] = {0x30u, 0x34u, 0x38u, 0x3Cu};
    static constexpr int8_t kKinds[4] = {kDlsHeadL, kDlsHeadR,
                                         kDlsTailL, kDlsTailR};
    bool tailItems = false;
    for (int32_t i = 0; i < mode.itemCount; ++i)
        if (mode.items[i].kind == kDlsTailL ||
            mode.items[i].kind == kDlsTailR)
            tailItems = true;
    for (int32_t w = 0; w < 4; ++w) {
        uint32_t word = snap[kOffs[w] / 4];
        bool seen = false;
        uint32_t seq = 0;
        for (int32_t i = 0; i < mode.itemCount; ++i)
            if (mode.items[i].kind == kKinds[w]) {
                seq = mode.items[i].seq;  // last item wins
                seen = true;
            }
        if (seen)
            word = DlsBitReverse32(seq);
        else if (w >= 2 && !tailItems && mode.tails != 0)
            word = mode.tails == 1 ? 0u : 0xFFFFFFFFu;
        out[w] = word;
    }
}
// One light's four record words under a stage, against the
// snapshot `snap` (word-indexed like g_dlsMemSnap):
//   flash (+0x20): the mode item's sequence, bit-reversed, for
//     lights the mode names; 0 (dark) for lights it does not.
//   phase (+0x14): the item's authored phase bits when the mode
//     names the light with one; the snapshot word otherwise.
//   f18 (+0x18): the stage's steady recipe float (steadyF18)
//     when the stage's steady master is on and the light is in
//     its set; the snapshot word otherwise. The members'
//     sequences are already baked all-ones in the file — the
//     pattern source is the file, never a forced sequence here.
//   color (+0x38): the snapshot (stock) colour scaled by the
//     stage's brightness when it carries one; the snapshot word
//     otherwise. No authored colour ever lands — the base is
//     always the verify-proven stock word.
void DlsComposeLightWords(const DlsMode& mode, int32_t light,
                          const uint32_t* snap, uint32_t& flash,
                          uint32_t& phase, uint32_t& f18,
                          uint32_t& color) {
    const uint32_t base = (0x48u + uint32_t(light) * 0x48u) / 4u;
    uint32_t parserWord = 0;
    int16_t ph = -1;
    for (int32_t i = 0; i < mode.itemCount; ++i) {
        const DlsSeqItem& it = mode.items[i];
        if (it.kind == kDlsSiren && it.id == light + 1) {
            parserWord = it.seq;  // last matching item wins
            if (it.phase >= 0) ph = it.phase;  // last phase wins
        }
    }
    flash = DlsBitReverse32(parserWord);
    phase = ph >= 0 ? DlsPhaseWordForHundredths(ph)
                    : snap[base + kDmPhaseOff / 4];
    f18 = (mode.steadyOn && (mode.steadySet & (1u << uint32_t(light))))
              ? FloatBits(mode.steadyF18)
              : snap[base + kDmF18Off / 4];
    color = mode.brightness >= 0
                ? DlsScaleColorWord(snap[base + kDmColorOff / 4],
                                    mode.brightness)
                : snap[base + kDmColorOff / 4];
}
// Compose a whole stage into a block IMAGE (word-indexed like
// the snapshot): every record word DlsMemApplyMode writes, plus
// the header rate word and all four head/tail header words.
// The boot self-test's residue proof runs on this — stage B
// composed over stage A's image must equal stage B composed
// over the stock image, word for word, header included.
void DlsComposeStageImage(const DlsMode& mode, const uint32_t* snap,
                            uint32_t* img) {
    for (int32_t light = 0; light < kSigLights; ++light) {
        uint32_t flash = 0, phase = 0, f18 = 0, color = 0;
        DlsComposeLightWords(mode, light, snap, flash, phase, f18,
                             color);
        const uint32_t base = (0x48u + uint32_t(light) * 0x48u) / 4u;
        img[base + kDmPhaseOff / 4] = phase;
        img[base + kDmF18Off / 4] = f18;
        img[base + kDmFlashSeqOff / 4] = flash;
        img[base + kDmColorOff / 4] = color;
    }
    img[0x2C / 4] = DlsStageRateWord(mode, snap[0x2C / 4]);
    uint32_t ht[4];
    DlsComposeHeadTailWords(mode, snap, ht);
    img[0x30 / 4] = ht[0];
    img[0x34 / 4] = ht[1];
    img[0x38 / 4] = ht[2];
    img[0x3C / 4] = ht[3];
}
// ----- Phase 4 compose (declared configs) --------------------------------------
// The full record word set under the SirenEditor format spec §4
// (the steady recipe) and §5.4 (brightness / corona), mirrored
// from the editor's backend so both consumers compose the same
// stage to the same words. LEGACY configs keep the 4-word
// compose above, bit-for-bit — this path runs only for configs
// carrying a <Stages> declaration.
// Whether stage's steady recipe claims this light: the master
// is On and the light is in the authored set.
bool DlsSteadyMember(const DlsMode& mode, int32_t light) {
    return mode.steadyOn &&
           (mode.steadySet & (1u << uint32_t(light))) != 0;
}
// The corona word at brightness h (hundredths, > 100): the
// STOCK SNAPSHOT's per-record float scaled by the same
// multiplier the colour scales by (editor's EdScaleCoronaWord:
// float32 from the snapshot bits, one multiply, back to bits —
// never live memory, so re-applying a stage cannot compound).
uint32_t DlsScaleCoronaWord(uint32_t stockWord, int32_t hundredths) {
    union {
        float f;
        uint32_t u;
    } cvt;
    cvt.u = stockWord;
    cvt.f = cvt.f * (float(hundredths) * 0.01f);
    return cvt.u;
}
// The compensated peak start (+0x18) for a steady member (and
// for every light of a Breathe-Off stage — the editor's
// peak-start-only class): wrap2pi(pi - stagger), stagger = the
// light's index counted against its direction from its
// EFFECTIVE delta — the authored phase= when the light's item
// carries one, else the stock +0x14 float (the editor's
// 2026-11-07 direction x steady fix: the game computes the
// freeze stagger from the LIVE delta). The wrap is spelled out
// in double (trunc toward zero), no libm.
float DlsFloatFromBits(uint32_t u) {
    float f = 0.0f;
    __builtin_memcpy(&f, &u, sizeof(f));
    return f;
}
uint32_t DlsSteadyPeakWord(const DlsMode& mode, int32_t light,
                           const uint32_t* snap) {
    const uint32_t base =
        (0x48u + uint32_t(light) * uint32_t(kDmRecordSize)) / 4u;
    uint32_t deltaWord = snap[base + kDmPhaseOff / 4];
    for (int32_t i = 0; i < mode.itemCount; ++i) {
        const DlsSeqItem& it = mode.items[i];
        if (it.kind == kDlsSiren && it.id == light + 1 &&
            it.phase >= 0)
            deltaWord = DlsPhaseWordForHundredths(it.phase);
    }
    const float delta = DlsFloatFromBits(deltaWord);
    const uint32_t tail = snap[base + kDmTailOff / 4];
    const bool dirBack = ((tail >> 8) & 0xFFu) != 0;
    const double stagger =
        double(dirBack ? (20 - light) : light) * double(delta);
    constexpr double kPi = 3.141592653589793;
    constexpr double kTwoPi = 6.283185307179586;
    double s = kPi - stagger;
    const double q = s / kTwoPi;
    const double t = double(int64_t(q)); // trunc toward zero
    s -= t * kTwoPi;
    if (s < 0) s += kTwoPi;
    return FloatBits(float(s));
}
// The seven words one light's record takes under a declared
// stage. flash / phase follow the legacy derivation (authored
// sequence bit-reversed; authored phase else stock); colour
// takes the authored color= as its base when present (the
// record's stock alpha rides), scaled by brightness exactly
// like a stock base; corona is the stock word unless brightness
// exceeds 1.00, when it scales from the snapshot float.
void DlsComposeLightWordsV2(const DlsMode& mode, int32_t light,
                            const uint32_t* snap, uint32_t& flash,
                            uint32_t& phase, uint32_t& f18,
                            uint32_t& speed, uint32_t& tail,
                            uint32_t& corona, uint32_t& color) {
    const uint32_t base =
        (0x48u + uint32_t(light) * uint32_t(kDmRecordSize)) / 4u;
    flash = 0;
    phase = snap[base + kDmPhaseOff / 4];
    int32_t authoredColor = -1;
    for (int32_t i = 0; i < mode.itemCount; ++i) {
        const DlsSeqItem& it = mode.items[i];
        if (it.kind != kDlsSiren || it.id != light + 1) continue;
        flash = DlsBitReverse32(it.seq);
        if (it.phase >= 0)
            phase = DlsPhaseWordForHundredths(it.phase);
        if (it.color >= 0) authoredColor = it.color;
    }
    const bool member = DlsSteadyMember(mode, light);
    if (member) {
        f18 = DlsSteadyPeakWord(mode, light, snap);
        speed = 0;
        tail = snap[base + kDmTailOff / 4] & ~0x00010000u;
    } else if (!mode.breatheOn) {
        // Breathe-Off stage, non-member: peak start only —
        // speed and tail stay stock (the editor's class (b)).
        f18 = DlsSteadyPeakWord(mode, light, snap);
        speed = snap[base + kDmSpeedOff / 4];
        tail = snap[base + kDmTailOff / 4];
    } else {
        f18 = snap[base + kDmF18Off / 4];
        speed = snap[base + kDmSpeedOff / 4];
        tail = snap[base + kDmTailOff / 4];
    }
    const uint32_t snapColor = snap[base + kDmColorOff / 4];
    uint32_t cbase = snapColor;
    if (authoredColor >= 0)
        cbase = (snapColor & 0xFF000000u) | uint32_t(authoredColor);
    color = mode.brightness >= 0
                ? DlsScaleColorWord(cbase, mode.brightness)
                : cbase;
    corona = snap[base + kDmCoronaOff / 4];
    if (mode.brightness > 100)
        corona = DlsScaleCoronaWord(corona, mode.brightness);
}
// The V2 stage image (the self-test's residue proof surface
// for declared stages): every word DlsMemApplyMode writes for
// a declared config, plus the header words.
void DlsComposeStageImageV2(const DlsMode& mode, const uint32_t* snap,
                            uint32_t* img) {
    for (int32_t light = 0; light < kSigLights; ++light) {
        uint32_t flash = 0, phase = 0, f18 = 0, speed = 0, tail = 0,
                 corona = 0, color = 0;
        DlsComposeLightWordsV2(mode, light, snap, flash, phase, f18,
                               speed, tail, corona, color);
        const uint32_t base = (0x48u + uint32_t(light) * 0x48u) / 4u;
        img[base + kDmPhaseOff / 4] = phase;
        img[base + kDmF18Off / 4] = f18;
        img[base + kDmSpeedOff / 4] = speed;
        img[base + kDmFlashSeqOff / 4] = flash;
        img[base + kDmTailOff / 4] = tail;
        img[base + kDmCoronaOff / 4] = corona;
        img[base + kDmColorOff / 4] = color;
    }
    img[0x2C / 4] = DlsStageRateWord(mode, snap[0x2C / 4]);
    uint32_t ht[4];
    DlsComposeHeadTailWords(mode, snap, ht);
    img[0x30 / 4] = ht[0];
    img[0x34 / 4] = ht[1];
    img[0x38 / 4] = ht[2];
    img[0x3C / 4] = ht[3];
}
// Self-test readers over a parsed mode: the phase the LAST siren
// item for `id` carries (-1 = the light has no authored phase),
// and how many siren items carry a phase at all.
int32_t DlsTestItemPhase(const DlsMode& mode, int32_t id) {
    int32_t ph = -1;
    for (int32_t i = 0; i < mode.itemCount; ++i)
        if (mode.items[i].kind == kDlsSiren && mode.items[i].id == id)
            ph = mode.items[i].phase;
    return ph;
}
int32_t DlsTestPhaseCount(const DlsMode& mode) {
    int32_t n = 0;
    for (int32_t i = 0; i < mode.itemCount; ++i)
        if (mode.items[i].kind == kDlsSiren && mode.items[i].phase >= 0)
            ++n;
    return n;
}
// Whether the stage authors a colour for this light (the
// white-lamp carve-out's one disposition, §6.5).
bool DlsModeAuthorsColor(const DlsMode& mode, int32_t light) {
    for (int32_t i = 0; i < mode.itemCount; ++i)
        if (mode.items[i].kind == kDlsSiren &&
            mode.items[i].id == light + 1 && mode.items[i].color >= 0)
            return true;
    return false;
}
// The §6.5 disposition for one lamp of one stage, factored out
// of DlsMemApplyMode so the host suite pins it over the whole
// default corpus: true = the colour rule leaves the lamp's
// record wholly untouched (no word is written); false = the
// lamp takes the composed-record write like any other lamp. A
// white lamp is skipped UNLESS a declared stage authors its
// colour — and then it takes the FULL composed record (the
// same DlsComposeLightWordsV2 word set a normal lamp writes:
// flash, phase, f18, speed, tail, corona, colour), not the
// colour word alone. The colour-only form (the standing
// behaviour since 2026-11-14) recoloured the lamp but left it
// on its stock flash pattern while its authored group ran the
// config's — fbi/fbi2 Stage 1's rear lamp 11 amber but out of
// sync with lamps 12/13/14 (hardware verdict 2026-11-16; the
// same trap sat on police3 fascia 10/11 and policet centre 4).
// This supersedes the colour-only form for exactly that case;
// a white lamp with NO authored colour keeps the full
// protection — no writes at all (the headlight rule).
bool DlsColorRuleSkipsLamp(int32_t settingId, const DlsMode& mode,
                           int32_t light, bool newFormat) {
    return DlsMemIsWhiteLamp(settingId, light) &&
           !(newFormat && DlsModeAuthorsColor(mode, light));
}
// Apply one mode to one PHYSICAL block. The id argument is
// the physical id — the vehicle's resolved model-info index
// (DlsResolveBinding in DlsMemSync), NOT the carcols id the
// config was selected by: the block, the §6 verify against
// the physical setting's carcols signature, the snapshot,
// the verify latch and the white-lamp rule are all the
// physical block's own. Every light's record words
// are written (see DlsComposeLightWords / the V2 compose) —
// except the white lamps the colour rule skips (see
// DlsColorRuleSkipsLamp): a white lamp with NO authored colour
// is never touched, in any setting, by any config. The ONE
// declared-format exception (§6.5): a stage that authors a
// colour for a white lamp writes that lamp's FULL composed
// record — the same seven V2 words as any other lamp — so the
// lamp joins its authored group in pattern as well as colour
// (2026-11-16; this supersedes the 2026-11-14 colour-word-only
// form for exactly this case). Brightness alone never unskips
// a white lamp. RotationSeq (+0x0C) likewise stays stock: no
// field of the contract writes it.
// Returns 1 = applied, 0 = table not ready (retry later),
// -1 = failed (verify gate or write fault; fail dark).
int32_t DlsMemApplyMode(int32_t physId, const DlsMode& mode,
                        bool newFormat) {
    DlsMemState& m = g_dlsMem;
    if (!m.finished || !m.found) return 0;
    if (physId <= 0 || physId >= 16) return -1;
    if (g_dlsMemIdState[physId] == 2) return -1;
    const uint64_t block = DlsMemBlockFor(physId);
    if (!block) return -1;
    if (!g_dlsMemSnapValid || g_dlsMemSnapId != physId) {
        if (!DlsMemVerifyBlock(physId, block)) {
            g_dlsMemIdState[physId] = 2;
            ++m.verifyFails;
            m.diagDirty = true;
            return -1;
        }
        g_dlsMemIdState[physId] = 1;
        g_dlsMemSnapId = physId;
        g_dlsMemSnapValid = true;
    }
    for (int32_t light = 0; light < kSigLights; ++light) {
        const uint64_t rec = block + 0x48 +
                             uint64_t(light) * kDmRecordSize;
        uint32_t rb = 0;
        if (DlsColorRuleSkipsLamp(physId, mode, light, newFormat)) {
            // The colour rule: no word of this lamp's record is
            // written — a white lamp the stage authors no colour
            // for keeps its stock words whole (the headlight
            // protection). A white lamp WITH an authored colour
            // in a declared stage falls through and takes the
            // full composed record below, like any other lamp
            // (§6.5, 2026-11-16).
            continue;
        }
        if (newFormat) {
            uint32_t flash = 0, phase = 0, f18 = 0, speed = 0,
                     tail = 0, corona = 0, color = 0;
            DlsComposeLightWordsV2(mode, light, g_dlsMemSnap, flash,
                                   phase, f18, speed, tail, corona,
                                   color);
            if (!DmWriteWord32(rec + kDmFlashSeqOff, flash, rb) ||
                rb != flash ||
                !DmWriteWord32(rec + kDmPhaseOff, phase, rb) ||
                rb != phase ||
                !DmWriteWord32(rec + kDmF18Off, f18, rb) ||
                rb != f18 ||
                !DmWriteWord32(rec + kDmSpeedOff, speed, rb) ||
                rb != speed ||
                !DmWriteWord32(rec + kDmTailOff, tail, rb) ||
                rb != tail ||
                !DmWriteWord32(rec + kDmCoronaOff, corona, rb) ||
                rb != corona ||
                !DmWriteWord32(rec + kDmColorOff, color, rb) ||
                rb != color) {
                // Partial write: put the snapshot back.
                (void)DlsMemWriteSnapshotBack(block);
                return -1;
            }
            continue;
        }
        uint32_t flash = 0, phase = 0, f18 = 0, color = 0;
        DlsComposeLightWords(mode, light, g_dlsMemSnap, flash, phase,
                             f18, color);
        if (!DmWriteWord32(rec + kDmFlashSeqOff, flash, rb) ||
            rb != flash ||
            !DmWriteWord32(rec + kDmPhaseOff, phase, rb) ||
            rb != phase ||
            !DmWriteWord32(rec + kDmF18Off, f18, rb) || rb != f18 ||
            !DmWriteWord32(rec + kDmColorOff, color, rb) ||
            rb != color) {
            // Partial write: put the snapshot back before failing.
            (void)DlsMemWriteSnapshotBack(block);
            return -1;
        }
    }
    // Header words (LIVELIGHTS-STAGE-PREP §§4/5): the clock (BPM) at
    // header +0x2C and ALL FOUR head/tail sequencer words
    // (+0x30/+0x34/+0x38/+0x3C) are written deterministically on
    // every apply — the mode's authored value when it carries
    // one, otherwise the stock word out of the snapshot
    // (DlsComposeHeadTailWords) — so a stage never inherits the
    // previous stage's clock or head/tail state, and the
    // snapshot restore on release returns the whole header to
    // stock. (The BPM write is the load-bearing half of
    // steadylight: steady sequences at the stock BPM still
    // flash — Livelights v7 hardware proof.)
    {
        const uint32_t bpmWord =
            DlsStageRateWord(mode, g_dlsMemSnap[0x2C / 4]);
        uint32_t ht[4];
        DlsComposeHeadTailWords(mode, g_dlsMemSnap, ht);
        uint32_t rb = 0;
        if (!DmWriteWord32(block + 0x2C, bpmWord, rb) || rb != bpmWord ||
            !DmWriteWord32(block + 0x30, ht[0], rb) || rb != ht[0] ||
            !DmWriteWord32(block + 0x34, ht[1], rb) || rb != ht[1] ||
            !DmWriteWord32(block + 0x38, ht[2], rb) || rb != ht[2] ||
            !DmWriteWord32(block + 0x3C, ht[3], rb) || rb != ht[3]) {
            (void)DlsMemWriteSnapshotBack(block);
            return -1;
        }
    }
    m.apBlock = block;
    ++m.applies;
    m.diagDirty = true;
    return 1;
}
// The vehicle selection scene's siren audition owns the backend
// while it is up (the selector writes this flag): the instance's
// per-tick sync below stands down, and the scene's own sync (in
// GarageSceneTick, later in Run()'s order) is the only writer —
// the reconciler's single-applied-state discipline is preserved,
// the desire's owner is what changes.
bool g_sceneSirenOwnsSync = false;
// Reconcile the applied state with the instance's desire, once per
// tick. Restore triggers (§6): stage -> the no-stage sentinel /
// detach (no desire),
// the active id changes, the config object changes, and a
// default-siren stage taking over a written id. A stage change on
// the same id + config needs no restore-first: ApplyMode rewrites
// every record word it owns (all but the never-written white lamps).
// The stage argument is a stage NUMBER (stages[stage] 1:1 —
// legacy 0..3, declared 1..8) or kDlsStageOff for no desire
// (LIVELIGHTS-STAGE-PREP §1; Phase 4 for the declared range).
void DlsMemSync(bool active, const DlsCfg* cfg, int32_t stage,
                int32_t settingId, Vehicle veh) {
    DlsMemState& m = g_dlsMem;
    int32_t wantId = 0;
    const DlsMode* wantMode = nullptr;
    bool wantDefault = false;
    if (active && cfg && stage >= 0 && stage <= 8 && settingId > 0) {
        wantId = settingId;
        wantMode = &cfg->stages[stage];
        // The stock stage takes the default/restore path BY
        // NUMBER, whatever the mode in the slot says — producers
        // canonicalize the slot to the stock mode
        // (applyDefaultSiren set), and this term makes the rule
        // structural so no cfg provenance can ever apply stock
        // content. Legacy: the reserved Stage 3 (§1 final
        // model); declared: the config's own stockStageNum.
        wantDefault = wantMode->applyDefaultSiren ||
                      stage == cfg->stockStageNum;
    }
    if (!m.apActive && !wantId) return;
    if (m.apActive && wantId && m.apId == wantId &&
        m.apStage == stage && m.apCfg == cfg &&
        m.apDefault == wantDefault)
        return;  // already exactly there (written or default-held)
    if (m.apWritten && (!wantId || wantId != m.apId || cfg != m.apCfg))
        DlsMemRestoreApplied();
    if (!wantId) {
        m.apActive = false;
        m.apWritten = false;
        m.apDefault = false;
        m.apId = 0;
        m.apPhysId = 0;
        m.apStage = kDlsStageDefault;
        m.apCfg = nullptr;
        g_dlsStageLog.valid = false;
        return;
    }
    if (wantDefault) {
        // PC meaning: the stock snapshot owns the table; the
        // engine writes nothing for this id while the stage holds.
        // This branch IS the Stage 3 apply (§1 final model): the
        // restore above it (DlsMemRestoreApplied — the full block:
        // sequence records AND header BPM/head/tail words) returns
        // whatever stages 0-2 wrote to stock, and the hold keeps it
        // there — one place, shared by apply-default stages and
        // the reserved Stage 3 alike.
        if (m.apWritten && m.apId == wantId) DlsMemRestoreApplied();
        // The hold writes nothing, but the applied state still
        // names this car's physical block (the rate diagnostic
        // reads it) — resolve the binding like an apply does.
        int32_t heldIndex = -1;
        bool heldFb = true;
        char heldName[32] = {};
        const int32_t heldPhys = DlsResolveBinding(
            wantId, veh, &heldIndex, &heldFb, heldName,
            int32_t(sizeof(heldName)));
        m.apActive = true;
        m.apWritten = false;
        m.apDefault = true;
        m.apId = wantId;
        m.apPhysId = heldPhys;
        m.apStage = stage;
        m.apCfg = cfg;
        g_dlsStageLog.valid = false;  // stock-held: nothing written
        m.diagDirty = true;
        return;
    }
    if (m.failLatched && m.failId == wantId && m.failStage == stage &&
        m.failCfg == cfg)
        return;  // known-bad target; wait for a different desire
    // The render binding: the physical block this desire's
    // writes go to is the one the vehicle's stored model-info
    // index names (the FIB conviction — see the resolution
    // section). A refused read falls back to the carcols id
    // and never blocks the apply.
    int32_t bindIndex = -1;
    bool bindFb = true;
    char bindName[32] = {};
    const int32_t physId = DlsResolveBinding(
        wantId, veh, &bindIndex, &bindFb, bindName,
        int32_t(sizeof(bindName)));
    const int32_t r = DlsMemApplyMode(physId, *wantMode, cfg->hasDecl);
    if (r == 1) {
        m.apActive = true;
        m.apWritten = true;
        m.apDefault = false;
        m.apId = wantId;
        m.apPhysId = physId;
        m.apStage = stage;
        m.apCfg = cfg;
        m.failLatched = false;
        // The fix's receipt: the binding this apply used.
        DlsBindRecord(wantId, bindName, bindIndex, physId, m.apBlock,
                      bindFb);
        // Publish the applied stage's counts for stations.txt:
        // what the loaded config carried is what the log shows.
        DlsStageLog& S = g_dlsStageLog;
        S.valid = true;
        S.stage = stage;
        S.items = wantMode->itemCount;
        S.phases = 0;
        for (int32_t i = 0; i < wantMode->itemCount; ++i)
            if (wantMode->items[i].kind == kDlsSiren &&
                wantMode->items[i].phase >= 0)
                ++S.phases;
        S.steady = 0;
        for (int32_t i = 0; i < kDlsMaxLights; ++i)
            if (wantMode->steadySet & (1u << uint32_t(i))) ++S.steady;
        S.steadyOn = wantMode->steadyOn ? 1 : 0;
        S.bright = wantMode->brightness;
        S.boost = wantMode->boost ? 1 : 0;
        S.bpm = wantMode->bpm;
        S.siren = wantMode->siren;
        S.pin = wantMode->pin ? 1 : 0;
        {
            int32_t mp = -1, yp = -1;
            DlsSirenDemand(wantMode, stage == cfg->stockStageNum,
                           mp, yp);
            S.mute = mp;
            S.yield = yp;
        }
        S.pull = wantMode->pullover;
        S.breathe = wantMode->breatheOn ? 1 : 0;
    } else if (r == -1) {
        m.failLatched = true;
        m.failId = wantId;
        m.failStage = stage;
        m.failCfg = cfg;
        Notify("DLS: setting verify failed - stage not applied");
    }
    // r == 0: the table isn't located yet; the desire stays
    // pending and lands on a later tick once the scan finishes.
}
// Drop all applied state (instance shutdown / vehicle gone):
// restore first if a block is written.
void DlsMemReleaseAll() {
    DlsMemState& m = g_dlsMem;
    if (m.apWritten) DlsMemRestoreApplied();
    m.apActive = false;
    m.apWritten = false;
    m.apDefault = false;
    m.apId = 0;
    m.apPhysId = 0;
    m.apStage = kDlsStageDefault;
    m.apCfg = nullptr;
    g_dlsStageLog.valid = false;
}
bool DlsMemReady() { return g_dlsMem.finished && g_dlsMem.found; }
// Advance the boot locate one slice. Called from Run() every
// tick; the other subsystems never wait on it. The first call
// stamps the locate clock (time-to-found is measured from here
// to DmFinishScan, on the game timer).
void DlsMemTick() {
    DlsMemState& m = g_dlsMem;
    if (m.phase != 3 && m.locateStartMs < 0)
        m.locateStartMs = MISC::GET_GAME_TIMER();
    switch (m.phase) {
        case 0: DmWalkStep(); break;
        case 2: DmScanStep(); break;
        default: break;  // 3 = done
    }
}

// ----- Phase 2 natives (probed once, every feature degrades cleanly) -----------
Phase2Natives g_p2n;
void ProbePhase2Natives() {
    if (g_p2n.probed) return;
    g_p2n.probed = true;
    g_p2n.setExtra = nativeIsAvailable(0x45a6ea15139a0c54ULL);
    g_p2n.extraOn = nativeIsAvailable(0xc49329a4e58d025bULL);
    g_p2n.extraExists = nativeIsAvailable(0x2c52b3cc96343f32ULL);
    g_p2n.setSiren = nativeIsAvailable(0xbf0ddddacd98c554ULL);
    g_p2n.setInd = nativeIsAvailable(0xffcd7c1bd59ed815ULL);
    g_p2n.lightsState = nativeIsAvailable(0x9a899383ad37fc41ULL);
    g_p2n.setLights = nativeIsAvailable(0xe5283b3a324d3fb0ULL);    // SET_VEHICLE_LIGHTS
    g_p2n.setFullbeam = nativeIsAvailable(0x7eeabc35fcfa08b7ULL);  // SET_VEHICLE_FULLBEAM
    g_p2n.vehIn = nativeIsAvailable(0xb3ff0049c1fd38ecULL);
    g_p2n.inAnyVeh = nativeIsAvailable(0xd5c6b5e3b93a5edcULL); // IS_PED_IN_ANY_VEHICLE
    g_p2n.inVeh = nativeIsAvailable(0xf6f5d18ef8eab859ULL);    // IS_PED_IN_VEHICLE
    g_p2n.seatPed = nativeIsAvailable(0xab793ea186ab8daaULL);
    g_p2n.createVeh = nativeIsAvailable(0xba715a7beba5a1f9ULL);
    g_p2n.groundVeh = nativeIsAvailable(0x9f65b3bafa302a65ULL);
    g_p2n.delVeh = nativeIsAvailable(0xd59cc8123fd1a789ULL);
    g_p2n.mission = nativeIsAvailable(0x2d58a6131679d82cULL);
    g_p2n.plate = nativeIsAvailable(0x2c2f2f6bee7ac7e7ULL);
    g_p2n.freezePos = nativeIsAvailable(0x5c65dddc219b3aa5ULL);
    g_p2n.engineOn = nativeIsAvailable(0x371d594409a68a18ULL);
    g_p2n.doorsLocked = nativeIsAvailable(0x3b2646b62e7bbe11ULL);
    g_p2n.warpPed = nativeIsAvailable(0xa9f390242f9eb2e1ULL);
    g_p2n.muteSirens = nativeIsAvailable(0xaf026bfb427d2c6fULL);
    g_p2n.actAsIfSiren =
        nativeIsAvailable(0xa0525d286052cdd0ULL);  // SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON
    g_p2n.sirenState = nativeIsAvailable(0xe3f9ed416083bae0ULL);  // IS_VEHICLE_SIREN_ON
    g_p2n.sirenAudio = nativeIsAvailable(0xfd37e16f7768e05aULL);  // IS_VEHICLE_SIREN_AUDIO_ON
    g_p2n.cutscene = nativeIsAvailable(0x496531e41fcf5116ULL);
    g_p2n.setCoords = nativeIsAvailable(0xc64b6e13a6a7f517ULL);
    g_p2n.groundZ = nativeIsAvailable(0x9cd4cbf2bbe10f00ULL);
    g_p2n.modelDims = nativeIsAvailable(0xb38ef75835faf667ULL);
    g_p2n.nearVeh = nativeIsAvailable(0x34faa537d539192cULL);
    g_p2n.nearPed = nativeIsAvailable(0xac48ff26faaa8dd0ULL);
    g_p2n.nearObj = nativeIsAvailable(0x2d3cddf3fe35fca6ULL);
}

// The headlight handler's arming triplet (K-03 pin, 2026-10-20):
// HeadlightTick arms only when all three natives are registered.
// Ordering: ProbePhase2Natives is idempotent and this check calls
// it itself, and in Run() the per-frame ticks (HeadlightTick,
// DlsTick, OfficerVehicle consumers) already call it before
// test.Step() runs on every frame — so at stage 3 the flags are
// the resolved probe results, never a not-yet-probed false.
bool HeadlightProbesSelfTest() {
    ProbePhase2Natives();
    return g_p2n.lightsState && g_p2n.setLights && g_p2n.setFullbeam;
}

// The officer's current vehicle, honestly fetched. On this port
// GET_VEHICLE_PED_IS_IN keeps returning the ped's LAST vehicle
// after he steps out (convicted on hardware 2026-10-18, section
// 21.8: the walk-up gate logged why=onfoot at every window while
// the officer stood on the pavement), so the fetch is gated on
// IS_PED_IN_ANY_VEHICLE — the in-vehicle test the original
// (traffic.sc) and shipped MG code use as the gate everywhere,
// and the one DoorLock already used in this tree. Returns 0
// when he is on foot, whatever he last sat in.
Vehicle OfficerVehicle(Ped ped) {
    ProbePhase2Natives();
    if (!g_p2n.vehIn || !g_p2n.inAnyVeh ||
        !PED::IS_PED_IN_ANY_VEHICLE(ped, false))
        return 0;
    return PED::GET_VEHICLE_PED_IS_IN(ped, false);
}

// ----- DLS engine ---------------------------------------------------------------
// One instance, bound to the last DLS vehicle the player entered (the
// retired ELS engine's rule: a lit vehicle keeps running where it was
// left; entering another DLS vehicle moves the instance). Siren
// lights are NOT rendered here: the memory backend above writes the
// active stage into the settings table (DlsMemSync, driven from
// DlsTick) and the game's own sequencer plays it. What remains in
// this per-frame path is the indicator specials — the only specials
// with native drives. Head/tail special items are parsed but never
// applied by the memory backend's compose, not here (headlight
// rule as amended 2026-10-25: explicit items honoured).
// The stage walk (LIVELIGHTS-STAGE-PREP §1, cycle amended
// 2026-10-24): the cycle is the FIXED 0-1-2-3 in number order
// for EVERY config, wrapping — his ruling: "I want all 4
// staged 0-1-2-3." The declared Stages group no longer governs
// membership or walk order (the parser still reads it: it gates
// which modes land). There is NO Off in the cycle (his earlier
// ruling the same day); kDlsStageOff survives only as the
// internal no-stage sentinel (no config / detached), never a
// destination — from the sentinel (the only state outside the
// cycle) a step enters at 0 going forward, 3 going back. The
// cfg argument no longer shapes the walk; it stays in the
// signature because every caller resolves a config to step in,
// and a null config still means "no stage to step to".
// The stage walk (Phase 4 generalized): step within the
// config's own cycle (cfg.cycleStage / cycleLen — legacy the
// fixed {0,1,2,3}, declared the declared stages in number
// order), wrapping at both ends; a value outside the cycle
// (the OFF sentinel above all) enters at the front going
// forward, at the back going backward. For a legacy cycle this
// reproduces the old (cur + dir) mod 4 exactly.
int32_t DlsStageStep(const DlsCfg* cfg, int32_t cur, int32_t dir) {
    if (!cfg || cfg->cycleLen <= 0) return kDlsStageOff;
    int32_t idx = -1;
    for (int32_t i = 0; i < cfg->cycleLen; ++i)
        if (cfg->cycleStage[i] == cur) { idx = i; break; }
    if (idx < 0)
        return dir < 0 ? cfg->cycleStage[cfg->cycleLen - 1]
                       : cfg->cycleStage[0];
    int32_t next = (idx + dir) % cfg->cycleLen;
    if (next < 0) next += cfg->cycleLen;
    return cfg->cycleStage[next];
}
DlsInstance g_dls;

void DlsRunInstance(DlsInstance& in, int32_t now) {
    const DlsCfg& c = *in.cfg;
    const int32_t step = (now / kDlsStepMs) % 32;
    const DlsMode* mode =
        (in.stage >= 0 && in.stage <= 8) ? &c.stages[in.stage] : nullptr;
    // Special items: only the indicators are driven here
    // (genuinely per-side). Head/tail items fall through the
    // switch untouched — they are applied by the memory
    // backend's deterministic header compose (the headlight
    // rule as amended 2026-10-25: explicit items honoured,
    // absent channels keep the snapshot word), never by a
    // native drive in this per-frame path.
    uint8_t indWant = 0, indMask = 0;
    if (mode) {
        for (int32_t i = 0; i < mode->itemCount; ++i) {
            const DlsSeqItem& it = mode->items[i];
            const bool on = ((it.seq >> step) & 1u) != 0;
            switch (it.kind) {
                case kDlsIndL:
                    indMask |= 1;
                    if (on) indWant |= 1;
                    break;
                case kDlsIndR:
                    indMask |= 2;
                    if (on) indWant |= 2;
                    break;
                default: break;
            }
        }
    }
    if (indMask && g_p2n.setInd) {
        if (in.indState != indWant) {
            if (indMask & 1)
                VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, true,
                                                      (indWant & 1) != 0);
            if (indMask & 2)
                VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, false,
                                                      (indWant & 2) != 0);
            in.indState = indWant;
        }
    } else if (in.indState != 0xFF && g_p2n.setInd) {
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, true, false);
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, false, false);
        in.indState = 0xFF;
    }
    // apply_default_siren_settings needs no code here anymore: the
    // memory backend expresses it as "the id's block is restored to
    // stock and nothing is written while the stage holds" (the PC
    // meaning), and DlsMemSync owns that state. A handover mode's
    // own head/tail items are composed by that same backend apply
    // (explicit items honoured since 2026-10-25); they step
    // through nothing in THIS path. Its indicator items still
    // step as above.
}
void DlsAttach(DlsInstance& in, Vehicle veh, const DlsCfg* cfg,
               int32_t source, uint32_t model, int32_t sel) {
    in.veh = veh;
    in.cfg = cfg;
    in.source = source;
    in.sel = sel;
    in.model = model;
    in.stage = DlsInitialStage(cfg); // legacy: Stage 3; declared:
                                     // OFF (Phase 4 — a car starts
                                     // off, the table at stock)
    in.settingId = DlsSettingIdForModel(VehicleModelKey(model));
    in.indState = 0xFF;
}
void DlsShutdownInstance(DlsInstance& in) {
    // The memory backend restores any written block first: the
    // table write belongs to the player's session, not the car.
    DlsMemReleaseAll();
    if (in.veh && ENTITY::DOES_ENTITY_EXIST(in.veh)) {
        // No separate lights/tails restore here: the settings-
        // table words (head/tail header words included) are
        // restored by DlsMemReleaseAll above; the vehicle's own
        // native light state was never imposed by the instance.
        if (in.indState != 0xFF && g_p2n.setInd) {
            VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, true, false);
            VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, false, false);
        }
    }
    in.veh = 0;
    in.model = 0;
    in.source = 0;
    in.sel = 0;
    in.stage = DlsInitialStage(in.cfg); // reset to the attach state
    in.cfg = nullptr;
    in.settingId = 0;
    in.indState = 0xFF;
    // Detach is an episode boundary for the DLS runtime lines:
    // flush them to stations.txt now rather than leaving the
    // episode's tail to the throttled drain.
    StationLogFlush();
}
// D-pad Left tap/hold state (used in DlsTick): a tap shorter than
// kDleftHoldMs cycles the DLS stage; a hold at/past it toggles the
// siren's muted state once and consumes the press. The contract
// (reworked 2026-10-18 after StarkillerVv's eaten-tap report;
// dead paths and evidence in PHASE2-DLS-MEMORY.md): EVERY press
// produces exactly one action, exactly once — classification is
// by the press's measured duration, never by which branch a frame
// happened to sample, and a press whose context drops mid-press
// (menu opens, player leaves the vehicle) is classified at the
// drop instead of being silently discarded. The manual mute
// is a STORED state (reliability fix, 2026-11-08, on
// StarkillerVv's "mute toggle doesnt work reliably" report):
// g_dlsMutedLatent is the one truth and it is written to the
// vehicle by DlsSirenTick's per-frame Auto assertion. It is
// NEVER re-derived from the live audio state: the pre-fix
// press-edge capture read IS_VEHICLE_SIREN_AUDIO_ON as the
// mute truth, but the game's own audio gate
// (GetIsSirenAudioOn) also reads false inside the random
// engagement delay (bRandomlyDelaySiren), so an unmuted siren
// in its delay window captured as "muted" and the flip landed
// as a no-op — the toggle felt dead exactly when pressed
// right after engaging.
constexpr int32_t kDleftHoldMs = 600;
int32_t g_dleftPressAt = 0;
bool g_dleftDown = false;
bool g_dleftConsumed = false;
bool g_dlsMutedLatent = false;
// D-pad Down classifier state (Phase 4): the mute toggle's
// new home — same measured-duration discipline, its own press
// state so the two classifiers can never eat each other's
// press. Tap Down steps the ELS-way tone selection
// (2026-11-09, DlsToneTap below); hold Down is the toggle.
int32_t g_ddownPressAt = 0;
bool g_ddownDown = false;
bool g_ddownConsumed = false;
// Menu/LB suspension latches (2026-11-10): while a menu
// owns the pad or LB is held, the classifiers stand down
// (DlsTick) — a press in flight is swallowed whole, and a
// press still physically held when the suspension ends
// must not register as a fresh press: these latches hold
// the direction dead until the button is seen up again.
bool g_dleftSwallow = false;
bool g_ddownSwallow = false;
// The duty state DlsTick last saw, for the duty-start OFF
// edge (Phase 4: a declared-config car starts OFF at duty
// start too).
bool g_dlsDutyPrev = false;
// The siren stage legs' runtime state (the runtime shell,
// DlsSirenTick, lives in the pin/siren section below; the
// state sits here because the key machinery reads it — the
// runtime's own state lines are composed from it). Phase 4
// split the old single Off-stage latch into PER-LEG pins
// (format spec §3.4): mutePinned / yieldPinned say a stage
// leg currently holds this vehicle; a stage NEVER disengages
// the siren — the pins hold the vehicle audio-muted (per the
// mute pin) and/or the runtime's presentation state
// has_siren_on masked off (the yield pin at 0) while the
// system stays engaged and the lights burn. On LEGACY configs
// the yield pin ALSO writes that presentation to the game via
// ACT_AS_IF (the pre-Phase-4 mechanism, kept bit-for-bit);
// on DECLARED configs it writes nothing (amendment,
// 2026-11-07: ACT_AS_IF is additive-only in the game and
// cannot stop traffic yielding to an engaged siren). The
// yield leg's truthful reach was the mod's own state — and
// since the yield= retirement (2026-11-13) even that reach
// is gone: the effective-state helper is deleted, every mod
// consumer reads the plain native state, and a declared
// yield pin shows only in these state lines. The yield
// demand itself now comes from the siren= bundle alone —
// the authored yield= leg (field, parse, resolution) is
// removed whole.
struct DlsSirenRt {
    bool mutePinned = false;   // the mute leg holds this vehicle
    bool muteValue = false;    // the pinned mute value
    bool yieldPinned = false;  // the yield leg holds this vehicle
    bool yieldOff = false;     // the yield pin's value is OFF
                               // (effective has_siren_on masked)
    bool savedMuted = false;   // toggle latent at mute-pin entry
    bool actAsIf = true;       // last ACT_AS_IF value this runtime
                               // wrote (or the engagement-matched
                               // value it last synced to)
    bool actAsIfOwed = false;  // a legacy pin's ACT_AS_IF write
                               // is outstanding on veh — owed its
                               // one restore write (DlsSirenStep)
    bool actFailLogged = false; // the unavailable-native line ran
    bool muteFailLogged = false; // same, for the mute native
    Vehicle veh = 0;           // vehicle the pins belong to
    int32_t stage = -1;        // stage the state line last named
    int32_t stateStage = -1;   // stage the periodic counter owns
    int32_t lastStateAt = 0;   // last periodic state line (ms)
    int32_t stateLines = 0;    // periodic lines this latch/episode
    uint32_t logSig = 0xFFFFFFFFu;  // DlsSirenRtSignature of
                               // the last pushed rt line; the
                               // all-ones value is unreachable,
                               // so a fresh binding always
                               // pushes its first line
};
DlsSirenRt g_dlsSirenRt;
// The latch arithmetic for the siren runtime's own state
// line: hasSirenOn there is the runtime's presentation
// state — the native state masked by the yield pin at OFF
// (the legacy pin's ACT_AS_IF presentation, made visible
// in the log). The mod-internal EFFECTIVE siren state that
// used to consume this — DlsSirenEffectiveOn, which masked
// a native read by the yield pin for the player's staged
// vehicle — is DELETED (2026-11-13, the yield= retirement):
// its last reader, the traffic stop's siren-off ending
// sample, reads the plain native state now, in both DLS
// modes. No mod consumer masks a siren read by the yield
// pin anymore; the pin's remaining life is the legacy
// ACT_AS_IF write itself and these state lines.
bool DlsSirenApplyLatch(bool nativeOn, bool latch) {
    return nativeOn && !latch;
}
// The DLS master switch (2026-11-01, his spec): the persisted
// tools-store field, Off the marked state — no store yet (the
// boot window before Run publishes it) reads as the default,
// On. Every DLS-off behaviour keys off this one predicate.
bool DlsEnabled() { return !g_toolsStore || !g_toolsStore->dlsOff; }
// The previous tick's predicate, for the on/off edge in
// DlsTick: entering Off is a one-time teardown (the pin
// release in DlsOffEnterInstance), not a per-frame state.
bool g_dlsEnabledPrev = true;
// The traffic stop's gate/baseline siren read (declared in
// dls.h): the SOUNDING state — native on AND native audio on —
// in BOTH DLS modes (2026-11-13, his order: the DLS-Off rule
// universal; before, On read the yield-masked effective state
// here and Off read this). The audio read is the mute test
// both mute sources land in: DlsSirenTick's one write carries
// the resolved value (the mute pin's value while a stage's
// mute= leg holds the car, the manual latent otherwise) to
// SET_VEHICLE_HAS_MUTED_SIRENS, so the game's own audio state
// already knows the manual mute and a stage's forced mute
// alike; no parallel mute read exists or is needed. Off has
// no latch (DlsSirenTick never runs there), so the raw reads
// are the whole truth the gate needs. The yield leg masks
// NO read anymore: the gate stopped reading the masked
// state on 2026-11-13 (above), and the effective-state
// helper that carried the mask — whose last reader was the
// siren-off cancel's sample — was deleted with the yield=
// leg's retirement the same day; the cancel's sample reads
// the plain native state too.
bool DlsSirenGateState(Vehicle veh, bool nativeOn,
                       bool nativeAudioOn) {
    (void)veh;  // both modes now read the same state; the
                // vehicle selected the yield-masked read once
    return nativeOn && nativeAudioOn;
}
// Whole-mod draw census (fourth render-thread crash,
// 2026-11-15): the DLS leg — see the dls.h declaration.
// The stage is the staged instance's live stage; the
// siren read is the same native read DlsSirenTick makes
// every tick on the same vehicle.
bool DlsCensusState(int32_t& stageOut) {
    stageOut = g_dls.stage;
    if (!g_dls.veh) return false;
    return g_p2n.sirenState &&
           VEHICLE::IS_VEHICLE_SIREN_ON(g_dls.veh);
}
void DlsDleftCycleTap(DlsInstance& in) {
    // DLS Off (the master setting): the stage cycle is inert —
    // no step, no "DLS: N" feed. The hold half of the press is
    // handled by the classifier (in Off it switches the stock
    // siren off, 2026-11-08 — see DlsOffModeSirenOff).
    if (!DlsEnabled()) return;
    // Phase 4: the tap turns the siren ON and advances — from
    // the OFF state it enters the cycle's first stage (Stage 1
    // on a declared config); at the last stage it wraps to the
    // first (DlsStageStep over the config's own cycle). The
    // engage write is below (added 2026-11-08 — until then
    // this comment claimed an action the code never took).
    in.stage = DlsStageStep(in.cfg, in.stage, 1);
    // Help text (his rename, 2026-10-24): "DLS: N" — the word
    // "Stage" is gone. The sentinel outcome (no cycle to step
    // in — unreachable on this bound path) names nothing.
    if (in.stage == kDlsStageOff) return;
    // Phase 4 engagement (2026-11-08, his order "like pc
    // mod"): the tap IS the siren's on switch (PC DLS
    // CYCLE_STAGES engages). One write at the tap's single
    // firing, only when the siren reads off; an already-on
    // siren is left alone. The stage's mute= leg keeps
    // governing on top — a muted stage engages with its audio
    // muted and its lights burning, exactly as authored.
    if (g_p2n.setSiren && g_p2n.sirenState &&
        !VEHICLE::IS_VEHICLE_SIREN_ON(in.veh)) {
        VEHICLE::SET_VEHICLE_SIREN(in.veh, true);
        StrBuf eline;
        eline.Add("siren engage (tap)");
        DlsRtLogPush(eline.buf);
    }
    StrBuf m;
    m.Add("DLS: ");
    m.Num(in.stage);
    NotifyStage(m.buf);
}
// The D-pad Left HOLD under the Phase 4 scheme: siren OFF —
// the instance drops to the OFF state; the next sync restores
// the stock snapshot exactly once and DLS writes nothing while
// off. Already off: the press is consumed with no action (the
// state is the action's target and it already holds).
void DlsDleftHoldOff(DlsInstance& in) {
    if (in.stage == kDlsStageOff) return;
    in.stage = kDlsStageOff;
    // Phase 4 disengagement (2026-11-08, the hold's other
    // half — PC TOGGLE_STAGES' off): entering the OFF state
    // switches the siren itself off, sound and lights. One
    // write at the hold's single firing, only when the siren
    // reads on; before this write the hold moved only the
    // stage variable and left the siren sounding.
    if (g_p2n.setSiren && g_p2n.sirenState &&
        VEHICLE::IS_VEHICLE_SIREN_ON(in.veh)) {
        VEHICLE::SET_VEHICLE_SIREN(in.veh, false);
        StrBuf dline;
        dline.Add("siren disengage (hold-off)");
        DlsRtLogPush(dline.buf);
    }
    StrBuf line;
    line.Add("stage hold-off");
    DlsRtLogPush(line.buf);
    NotifyStage("DLS: Off");
}
// The D-pad Left HOLD while the DLS master setting is Off
// (2026-11-08, his order: "when holding left D-pad, dls off
// should turn siren off"): under the Phase 4 scheme hold-Left
// means siren OFF, so in Off mode — where the siren sounding
// is the game's own stock siren and no DLS stage state
// exists to drop — the hold switches that siren off directly.
// This replaces the 2026-11-01 legacy behaviour (hold-Left =
// the mute toggle) in Off mode only; mute lives on D-pad
// Down hold, which is DLS-On only, so Off mode has no mute
// toggle after this change. One write, at the hold's single
// firing: an already-off siren is a no-op (nothing claimed,
// nothing logged), and no DLS stage, mute or table state is
// touched — the next DLS-On attach starts from the stock
// state exactly as before.
void DlsOffModeSirenOff(Vehicle veh) {
    if (!g_p2n.setSiren) return; // no write, no claim (probe)
    if (!(g_p2n.sirenState && VEHICLE::IS_VEHICLE_SIREN_ON(veh)))
        return; // already off: nothing to do
    VEHICLE::SET_VEHICLE_SIREN(veh, false);
    StrBuf line;
    line.Add("siren off (DLS off mode)");
    DlsRtLogPush(line.buf);
}
// The mute toggle's firing (D-pad Down hold, DLS On): flip
// the STORED latent and write it — nothing is read live and
// nothing was captured at the press edge (the pre-fix
// DlsCaptureMuteBase press-edge capture, removed with this
// fix, derived the flip from IS_VEHICLE_SIREN_AUDIO_ON and
// ASSIGNED the latent from that read — the desync: the
// game's audio gate reads false inside its random engagement
// delay, so an unmuted siren captured as muted and the flip
// wrote "unmuted" back as a no-op). The flip here is a pure
// function of the player's own switch.
void DlsDleftFireHold(Vehicle veh) {
    if (!g_p2n.muteSirens) return; // no write, no claim (probe)
    const bool newMuted = !g_dlsMutedLatent;
    g_dlsMutedLatent = newMuted;
    VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(veh, newMuted);
    // Feed wording reflects observability: with the siren on the
    // flip is audible at once; with it off the flag is latent and
    // takes effect when the siren next engages. Single-instance,
    // as always (NotifyMute retires the previous line).
    const bool sirenOn =
        g_p2n.sirenState && VEHICLE::IS_VEHICLE_SIREN_ON(veh);
    if (sirenOn)
        NotifyMute(newMuted ? "Siren muted" : "Siren sound on");
    else
        NotifyMute(newMuted ? "Siren muted (latent)"
                            : "Siren sound on (latent)");
}

// ----- DLS buffer pin + siren runtime (v23) ---------------------------
// The pin half is the Livelights editor's EdPin runtime ported
// (its v8 pin section — the grounded chain/validation/offsets
// are cited there): a per-frame driver for the PLAYER's current
// vehicle instance. It engages while the instance's applied
// stage is 0-2, that stage's steady master is On and its pin
// slot is On; it writes ONLY the four proven arrays (A1 masks
// +0x54, T1 +0xA4, A2 masks +0xBC, T2 +0x10C) with the stage's
// pintimes mode, validates the buffer exactly like the editor
// before any write, and fails dark — never a write to
// unvalidated memory. It NEVER touches the A3 headlight pair
// (+0x164/+0x174), the +0x17C/+0x180 pair, or the +0x184/+0x188
// floats.
//
// The siren half is LIVELIGHTS-STAGE-PREP §2's semantics,
// built at StarkillerVv's direct order 2026-10-25 (the hold is
// released) and CORRECTED the same day on his hardware verdict:
// a siren="off" stage NEVER touches SET_VEHICLE_SIREN — the
// siren system stays engaged so the stage lighting burns (the
// first build's disengage killed the Stage 0/1 lights). While
// the Off stage runs, the stage latches the audio muted
// (SET_VEHICLE_HAS_MUTED_SIRENS true) and sets has_siren_on
// off (SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON false); the mod's
// own player-vehicle siren consumers read the same effective
// state. (The 2026-10-25 reading that this also made game AI
// treat the car as siren-off was SUPERSEDED 2026-11-07,
// hardware + game source: ACT_AS_IF is additive-only, reset
// every AI update, and traffic yields to any engaged siren —
// the write never gated AI. It survives on the legacy path
// bit-for-bit; the effective state is what the legs govern.)
// Leaving restores the prior Auto behaviour EXACTLY: muted
// returns to the manual toggle's latent and ACT_AS_IF is
// restored to match engagement. Auto stages (expressly
// Stage 2 with no
// siren=, and Stage 3 the stock slot) are governed SOLELY by
// the manual muted-siren toggle (g_dlsMutedLatent + the
// D-pad Left hold): the stage never forces mute or unmute
// there, the Stage 3 stock restore never touches mute state,
// and the Off latch releases INTO that rule — a mute set
// before/during the Off stage is honoured; the Off latch
// never leaks forward as a permanent mute.
//
// Phase 4 (2026-11-07): the single bundle latch is split
// into per-stage legs resolved by DlsSirenDemand — the
// mute= leg (the siren= bundle is its default source; an
// explicit leg overrides its own) and the bundle's yield
// half. The mute pin writes SET_VEHICLE_HAS_MUTED_SIRENS
// and fails dark on its missing native, exactly as above.
// The yield pin's write is FORMAT-SPLIT (amendment,
// 2026-11-07): on a legacy config it writes the ACT_AS_IF
// presentation as above (kept bit-for-bit); on a DECLARED
// config it writes NOTHING — the leg held the mod-internal
// effective state only, because the game yields to any
// engaged siren and no presentation write can change that
// while the lights run. (The authored yield= leg itself
// was retired 2026-11-13 — field, parse and leg resolution
// removed, and the effective-state mask deleted with it;
// the bundle is the yield demand's only remaining source.)
// Engagement is never written by either leg. His settled
// mute precedence: a stock stage's mute demand is Auto
// whatever the file says; Auto means the manual latent
// (now toggled by holding D-pad Down) applies; stage entry
// never resets it.
//
// PIN x SIREN coordination: the siren stays engaged on a
// siren="off" stage, so the pin uses its NORMAL gates on
// every stage — BeatNumber live included. (The first build's
// no-BeatNumber-gate exception and off-state watch existed
// only for the disengaged case and are removed.)
constexpr uint64_t kDlsPinGuidPoolOff = 0x3e62f10;
constexpr uint64_t kDlsPinSeqVtableOff = 0x2ECE7E8;
constexpr uint64_t kDlsPinMainImageSpan = 0x3f00000;
constexpr uint64_t kDlsPinVehAudioPtrOff = 0x860;
constexpr uint64_t kDlsPinAudioFlagsOff = 0xa0;
constexpr uint64_t kDlsPinBufClockOff = 0x14;  // f32 clock (ms)
constexpr uint64_t kDlsPinBufBeatOff = 0x18;   // BeatNumber
constexpr uint64_t kDlsPinBufA1MaskOff = 0x54;  // A1 masks
constexpr uint64_t kDlsPinBufT1Off = 0xA4;      // T1 times
constexpr uint64_t kDlsPinBufA2MaskOff = 0xBC;  // A2 masks
constexpr uint64_t kDlsPinBufT2Off = 0x10C;     // T2 times
constexpr int32_t kDlsPinDiagNone = 0;
constexpr int32_t kDlsPinDiagNoEntity = 1;      // guid -> pointer failed
constexpr int32_t kDlsPinDiagHop1 = 2;          // veh+0x48 -> component dead
constexpr int32_t kDlsPinDiagHop2 = 3;          // *(comp+0x30) -> host dead
constexpr int32_t kDlsPinDiagFingerprint = 4;   // host vtable mismatch
constexpr int32_t kDlsPinDiagHeader = 5;        // block header words mismatch
constexpr int32_t kDlsPinDiagNotWritable = 6;   // block span not writable
constexpr int32_t kDlsPinDiagSirenOff = 7;      // validated, BeatNumber < 0

uint64_t DlsPinReadU64(uint64_t addr) {
    return *reinterpret_cast<volatile uint64_t*>(addr);
}
uint8_t DlsPinReadU8(uint64_t addr) {
    return *reinterpret_cast<volatile uint8_t*>(addr);
}
float DlsPinReadF32(uint64_t addr) {
    return *reinterpret_cast<volatile float*>(addr);
}
uint64_t DlsPinMainBase() { return g_dlsMem.mainBase; }
void DlsPinChr(StrBuf& out, char c) {
    if (out.len < int(sizeof(out.buf)) - 1) out.buf[out.len++] = c;
    out.buf[out.len] = '\0';
}
void DlsPinHex8(StrBuf& out, uint32_t v) {
    for (int32_t s = 28; s >= 0; s -= 4) {
        const uint32_t d = (v >> s) & 0xFu;
        DlsPinChr(out, char(d < 10 ? '0' + d : 'A' + d - 10));
    }
}
// ----- guid pool resolution (src72, ported with the editor) --
struct DlsPinPool {
    uint64_t desc;
    uint64_t slots;
    uint64_t tags;
    uint64_t raw[5];
    int32_t f10;
    int32_t stride;
    int32_t freeHead;
    int32_t freeTail;
    uint32_t counter;
    bool read;
};
bool DlsPinReadPool(uint64_t ptrAddr, DlsPinPool& pf) {
    pf = DlsPinPool{};
    if (!DmReadable(ptrAddr, 8)) return false;
    const uint64_t desc = DlsPinReadU64(ptrAddr);
    if (!desc) return false;  // pool not constructed yet
    pf.desc = desc;
    if (!DmReadable(desc, 0x28)) return false;
    for (int i = 0; i < 5; ++i)
        pf.raw[i] = DlsPinReadU64(desc + uint64_t(i) * 8);
    pf.slots = pf.raw[0];
    pf.tags = pf.raw[1];
    pf.f10 = int32_t(uint32_t(pf.raw[2] & 0xffffffffu));
    pf.stride = int32_t(uint32_t(pf.raw[2] >> 32));
    pf.freeHead = int32_t(uint32_t(pf.raw[3] & 0xffffffffu));
    pf.freeTail = int32_t(uint32_t(pf.raw[3] >> 32));
    pf.counter = uint32_t(pf.raw[4] & 0xffffffffu);
    pf.read = true;
    return true;
}
bool DlsPinPoolSane(const DlsPinPool& pf) {
    return pf.read && pf.desc && pf.slots && pf.tags &&
           pf.stride > 0 && pf.stride <= 0x1000;
}
int DlsPinTagCheck(const DlsPinPool& pf, uint32_t guid,
                   uint8_t& tagByte, bool& seen) {
    seen = false;
    if (!DlsPinPoolSane(pf)) return 0;
    const uint32_t idx = guid >> 8;
    if (!DmReadable(pf.tags + idx, 1)) return 0;
    tagByte = DlsPinReadU8(pf.tags + idx);
    seen = true;
    if (tagByte == uint8_t(guid & 0xff)) return 1;
    if ((tagByte & 0x7f) == (guid & 0x7f)) return 2;
    return -1;
}
bool DlsPinSlotEntity(const DlsPinPool& pf, uint32_t idx,
                      uint64_t& q0, uint64_t& q1) {
    q0 = q1 = 0;
    if (!DlsPinPoolSane(pf)) return false;
    const uint64_t slot =
        pf.slots + uint64_t(uint32_t(pf.stride)) * idx;
    if (!DmReadable(slot, 16)) return false;
    q0 = DlsPinReadU64(slot);
    q1 = DlsPinReadU64(slot + 8);
    return true;
}
struct DlsPinStructEv {
    uint64_t entity;
    uint64_t vtable;
    uint64_t audio;
    uint64_t flags;
    int32_t step;
    bool ok;
};
bool DlsPinStructuralValidate(const DlsPinPool& pf, uint32_t idx,
                              DlsPinStructEv& ev) {
    ev = DlsPinStructEv{};
    if (!DlsPinPoolSane(pf)) { ev.step = 1; return false; }
    const uint64_t slot =
        pf.slots + uint64_t(uint32_t(pf.stride)) * idx;
    if (!DmReadable(slot, 16)) { ev.step = 1; return false; }
    ev.entity = DlsPinReadU64(slot + 8);
    if (!ev.entity) { ev.step = 2; return false; }
    if (!DmReadable(ev.entity, 8) ||
        !DmReadable(ev.entity + kDlsPinVehAudioPtrOff, 8)) {
        ev.step = 3;
        return false;
    }
    ev.vtable = DlsPinReadU64(ev.entity);
    if (ev.vtable < DlsPinMainBase() ||
        ev.vtable >= DlsPinMainBase() + kDlsPinMainImageSpan) {
        ev.step = 4;
        return false;
    }
    ev.audio = DlsPinReadU64(ev.entity + kDlsPinVehAudioPtrOff);
    if (!ev.audio) { ev.step = 5; return false; }
    const uint64_t flagsAddr = ev.audio + kDlsPinAudioFlagsOff;
    if (!DmReadable(flagsAddr, 8)) { ev.step = 6; return false; }
    ev.flags = DlsPinReadU64(flagsAddr);
    ev.ok = true;
    return true;
}
uint64_t g_dlsPinVehVtable = 0;  // captured by the resolver
uint64_t DlsPinResolveVeh(uint32_t guid) {
    if (!guid || guid == 0xffffffffu || !DlsPinMainBase())
        return 0;
    DlsPinPool pf;
    if (!DlsPinReadPool(DlsPinMainBase() + kDlsPinGuidPoolOff,
                        pf) ||
        !DlsPinPoolSane(pf))
        return 0;
    uint8_t tagByte = 0;
    bool seen = false;
    const int check = DlsPinTagCheck(pf, guid, tagByte, seen);
    DlsPinStructEv vev;
    const bool vehStruct =
        DlsPinStructuralValidate(pf, guid >> 8, vev);
    g_dlsPinVehVtable = vev.vtable;
    if (check > 0) {
        uint64_t q0 = 0, q1 = 0;
        if (DlsPinSlotEntity(pf, guid >> 8, q0, q1) && q1 &&
            DmReadable(q1, 8))
            return q1;
    }
    if (vehStruct) return vev.entity;
    return 0;
}
bool DlsPinVehAlive(uint64_t veh, uint32_t guid) {
    if (!veh || !guid || guid == 0xffffffffu) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(Vehicle(guid))) return false;
    if (!DmReadable(veh, 8)) return false;
    if (g_dlsPinVehVtable && DlsPinReadU64(veh) != g_dlsPinVehVtable)
        return false;
    if (!DmReadable(veh + kDlsPinVehAudioPtrOff, 8)) return false;
    return DlsPinReadU64(veh + kDlsPinVehAudioPtrOff) != 0;
}
// The sequencer chain (the editor's EdPinLocateBlock): veh+0x48
// -> component, *(comp+0x30) -> host (vtable fingerprint),
// block = host+0x170, header-verified (own-address low32,
// size 0x190, type 0x08000001), writable end-to-end.
// Returns a kDlsPinDiag* kind (None = located).
int32_t DlsPinLocateBlock(uint64_t veh, uint64_t& block,
                          uint32_t& h00, uint32_t& h04,
                          uint32_t& h0C) {
    block = 0;
    h00 = h04 = h0C = 0;
    if (!veh || !DmReadable(veh + 0x48, 8))
        return kDlsPinDiagHop1;
    const uint64_t comp = DlsPinReadU64(veh + 0x48);
    if (!comp) return kDlsPinDiagHop1;
    if (!DmReadable(comp + 0x30, 8)) return kDlsPinDiagHop2;
    const uint64_t host = DlsPinReadU64(comp + 0x30);
    if (!host || !DmReadable(host, 8)) return kDlsPinDiagHop2;
    if (DlsPinReadU64(host) !=
        DlsPinMainBase() + kDlsPinSeqVtableOff)
        return kDlsPinDiagFingerprint;
    const uint64_t b = host + 0x170;
    h00 = DmReadU32(b + 0);
    h04 = DmReadU32(b + 4);
    h0C = DmReadU32(b + 0x0c);
    if (!DmReadable(b, 0x190) || h04 != 0x190 ||
        h0C != 0x08000001u ||
        uint64_t(h00) != (b & 0xffffffffull))
        return kDlsPinDiagHeader;
    if (!DmQueryRange(b, 0x190, true))
        return kDlsPinDiagNotWritable;
    block = b;
    return kDlsPinDiagNone;
}

struct DlsPinState {
    bool engaged = false;   // writes are flowing (pin on logged)
    int32_t diagKind = 0;   // kDlsPinDiag* last logged this period
    uint32_t guid = 0;      // guid vehPtr was resolved for
    uint64_t vehPtr = 0;
    uint64_t block = 0;     // block the engagement is on
    // Locate cache (2026-10-25 lag fix): DlsPinLocateBlock's
    // chain walk + header proof + svc writability query runs
    // once per (vehicle, cfg, applied stage, setting); while
    // the key holds, the tick reuses cacheBlock behind the
    // two-word header spot-check (DlsPinHeaderPlausible) and
    // re-locates only when the key changes or the check fails.
    // The 80 word writes per frame are untouched — holding the
    // buffer against the game's rewrite is the pin's function.
    uint64_t cacheVeh = 0;
    const DlsCfg* cacheCfg = nullptr;
    int32_t cacheStage = -1;
    int32_t cacheSetting = -1;
    uint64_t cacheBlock = 0;
};
DlsPinState g_dlsPin;
// The locate-cache key test, pure so the boot self-test can
// pin it: a hit needs a located block and every key part equal.
bool DlsPinCacheHit(uint64_t cacheBlock, uint64_t cacheVeh,
                    const DlsCfg* cacheCfg, int32_t cacheStage,
                    int32_t cacheSetting, uint64_t veh,
                    const DlsCfg* cfg, int32_t stage,
                    int32_t setting) {
    return cacheBlock != 0 && cacheVeh == veh &&
           cacheCfg == cfg && cacheStage == stage &&
           cacheSetting == setting;
}
// The cached block's cheap per-frame validation: two of the
// header words DlsPinLocateBlock's proof pins (the block's
// self-address low32 and its size), one read each. A mismatch
// means the chain moved under the cache — drop it and let the
// full locate produce the proper diagnosis.
bool DlsPinHeaderPlausible(uint64_t block, uint32_t h00,
                           uint32_t h04) {
    return block != 0 && h04 == 0x190 &&
           uint64_t(h00) == (block & 0xffffffffull);
}
void DlsPinLogLine(const StrBuf& line) { DlsRtLogPush(line.buf); }
// One line per DISTINCT diagnosis, re-armed when the kind
// changes (the editor's discipline, verbatim line shapes).
void DlsPinDiag(int32_t kind, uint64_t block, uint32_t h00,
                uint32_t h04, uint32_t h0C) {
    if (kind == g_dlsPin.diagKind) return;
    g_dlsPin.diagKind = kind;
    StrBuf line;
    switch (kind) {
        case kDlsPinDiagNoEntity:
            line.Add("pin: no entity");
            break;
        case kDlsPinDiagHop1:
            line.Add("pin: chain hop 1 dead");
            break;
        case kDlsPinDiagHop2:
            line.Add("pin: chain hop 2 dead");
            break;
        case kDlsPinDiagFingerprint:
            line.Add("pin: host fingerprint mismatch");
            break;
        case kDlsPinDiagHeader:
            line.Add("pin: header mismatch +00=");
            DlsPinHex8(line, h00);
            line.Add(" +04=");
            DlsPinHex8(line, h04);
            line.Add(" +0C=");
            DlsPinHex8(line, h0C);
            break;
        case kDlsPinDiagNotWritable:
            line.Add("pin: block not writable");
            break;
        case kDlsPinDiagSirenOff:
            line.Add("pin: validated buf=");
            line.Hex64(block);
            line.Add(" siren off");
            break;
        default:
            return;
    }
    DlsPinLogLine(line);
}
void DlsPinEndEngagement() {
    if (!g_dlsPin.engaged) return;
    StrBuf line;
    line.Add("pin off");
    DlsPinLogLine(line);
    g_dlsPin.engaged = false;
    g_dlsPin.block = 0;
}
void DlsPinStandDown() {
    DlsPinEndEngagement();
    g_dlsPin.diagKind = 0;
    g_dlsPin.vehPtr = 0;
    g_dlsPin.guid = 0;
    g_dlsPin.cacheVeh = 0;
    g_dlsPin.cacheCfg = nullptr;
    g_dlsPin.cacheStage = -1;
    g_dlsPin.cacheSetting = -1;
    g_dlsPin.cacheBlock = 0;
}
// Per-frame pin driver (called from DlsTick). The gates are
// the editor's normal ones on EVERY stage: the siren stays
// engaged on a siren="off" stage (corrected §2 semantics), so
// BeatNumber is live there too and no exception exists.
void DlsPinTick(const DlsInstance& in, bool driving) {
    const DlsMode* mode =
        (in.stage >= 0 && in.stage < 3 && in.cfg)
            ? &in.cfg->stages[in.stage]
            : nullptr;
    const bool backendOk =
        g_dlsMem.apActive && g_dlsMem.apCfg == in.cfg &&
        g_dlsMem.apStage == in.stage && !g_dlsMem.apDefault &&
        g_dlsMem.apWritten;
    const bool enabled = mode && backendOk && mode->steadyOn &&
                         mode->pin;
    if (!enabled) {
        DlsPinEndEngagement();
        g_dlsPin.diagKind = 0;
        g_dlsPin.vehPtr = 0;
        g_dlsPin.guid = 0;
        return;
    }
    const uint32_t guid = driving ? uint32_t(in.veh) : 0;
    if (!guid) {
        DlsPinEndEngagement();
        g_dlsPin.vehPtr = 0;
        g_dlsPin.guid = 0;
        return;
    }
    if (guid != g_dlsPin.guid) {
        DlsPinEndEngagement();
        g_dlsPin.vehPtr = 0;
        g_dlsPin.guid = guid;
        g_dlsPin.diagKind = 0;
    }
    if (!g_dlsPin.vehPtr || !DlsPinVehAlive(g_dlsPin.vehPtr, guid)) {
        g_dlsPin.vehPtr = DlsPinResolveVeh(guid);
        if (!g_dlsPin.vehPtr) {
            DlsPinEndEngagement();
            DlsPinDiag(kDlsPinDiagNoEntity, 0, 0, 0, 0);
            return;
        }
    }
    uint64_t block = 0;
    uint32_t h00 = 0, h04 = 0, h0C = 0;
    // Locate, cached (2026-10-25 lag fix): the full chain walk
    // + svc writability proof runs on a key change or a failed
    // spot-check only; the steady frame reuses the block. The
    // beat read and the 80 pin writes below run every frame
    // either way — they are the pin's function.
    if (DlsPinCacheHit(g_dlsPin.cacheBlock, g_dlsPin.cacheVeh,
                       g_dlsPin.cacheCfg, g_dlsPin.cacheStage,
                       g_dlsPin.cacheSetting, g_dlsPin.vehPtr,
                       in.cfg, in.stage, g_dlsMem.apId)) {
        block = g_dlsPin.cacheBlock;
        h00 = DmReadU32(block + 0);
        h04 = DmReadU32(block + 4);
        if (!DlsPinHeaderPlausible(block, h00, h04))
            block = 0;  // the chain moved: full locate below
    }
    if (!block) {
        const int32_t locKind = DlsPinLocateBlock(
            g_dlsPin.vehPtr, block, h00, h04, h0C);
        if (locKind != kDlsPinDiagNone) {
            g_dlsPin.cacheBlock = 0;
            DlsPinEndEngagement();
            DlsPinDiag(locKind, 0, h00, h04, h0C);
            return;
        }
        g_dlsPin.cacheVeh = g_dlsPin.vehPtr;
        g_dlsPin.cacheCfg = in.cfg;
        g_dlsPin.cacheStage = in.stage;
        g_dlsPin.cacheSetting = g_dlsMem.apId;
        g_dlsPin.cacheBlock = block;
    }
    if (g_dlsPin.engaged && block != g_dlsPin.block)
        DlsPinEndEngagement();
    const int32_t beat =
        int32_t(DmReadU32(block + kDlsPinBufBeatOff));
    volatile uint32_t* t1 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsPinBufT1Off);
    volatile uint32_t* t2 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsPinBufT2Off);
    uint32_t fresh = 0;
    for (int32_t i = 0; i < 20; ++i) {
        if (t1[i] > fresh) fresh = t1[i];
        if (t2[i] > fresh) fresh = t2[i];
    }
    if (beat < 0) {
        // Siren off: validated, but no engagement and no
        // writes — the editor's normal gate, on every stage
        // (a siren="off" stage keeps the siren engaged, so
        // this only fires when the system is genuinely off).
        DlsPinEndEngagement();
        DlsPinDiag(kDlsPinDiagSirenOff, block, 0, 0, 0);
        return;
    }
    uint32_t pinTime = fresh;
    if (mode->pinClock) {
        const float clk = DlsPinReadF32(block + kDlsPinBufClockOff);
        if (clk > 0.0f) pinTime = uint32_t(clk);
    }
    if (!pinTime) return;  // beat live but no time yet: transient
    volatile uint32_t* a1 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsPinBufA1MaskOff);
    volatile uint32_t* a2 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsPinBufA2MaskOff);
    for (int32_t i = 0; i < 20; ++i) {
        a1[i] = 0xFFFFFFFFu;
        t1[i] = pinTime;
        a2[i] = 0xFFFFFFFFu;
        t2[i] = pinTime;
    }
    __asm__ volatile("" ::: "memory");
    if (!g_dlsPin.engaged) {
        StrBuf line;
        line.Add("pin on buf=");
        line.Hex64(block);
        line.Add(" times=");
        line.Add(mode->pinClock ? "clock" : "fresh");
        DlsPinLogLine(line);
        g_dlsPin.engaged = true;
        g_dlsPin.block = block;
        g_dlsPin.diagKind = 0;
    }
}

// ----- siren runtime (§2, built 2026-10-25, CORRECTED the same
// day on StarkillerVv's hardware verdict) --------------------------
// The transition table as a pure state machine (host-tested
// by the boot self-test): inputs are the stage's siren demand
// and the vehicle's live siren state plus the manual toggle's
// latent; outputs are the writes to issue this frame and the
// latch's next state. The runtime below is a thin shell over
// it — every row is decidable here, with no natives.
// CORRECTED SEMANTICS: an Off stage NEVER touches
// SET_VEHICLE_SIREN — engagement is not the stage's business
// and the siren system stays ON so the stage lighting burns
// (the first build's disengage killed the Stage 0/1 lights on
// hardware). There is no disengage output anywhere in this
// path.
// PHASE 4 ADDENDUM (2026-11-08): engagement IS owned one
// level up, by the D-pad Left input handlers — the tap
// engages the siren (DlsDleftCycleTap) and the hold into
// the OFF state disengages it (DlsDleftHoldOff), the PC DLS
// CYCLE_STAGES / TOGGLE_STAGES split he ordered. The stage
// legs in THIS runtime still never write SET_VEHICLE_SIREN:
// the paragraph above stands for stages, not for the keys.
//   latch: this runtime currently holds the vehicle on behalf
//     of an Off stage (audio muted + has_siren_on set off).
//   savedMuted: the manual toggle's latent captured when the
//     latch took (kept for the log; the exit restore uses the
//     toggle's CURRENT latent — the stored state only the
//     toggle itself ever changes — see DlsSirenTick).
//   setMuted/mutedValue: issue SET_VEHICLE_HAS_MUTED_SIRENS.
//     On the shell side the toggle's latent is never adopted
//     from the stage: on entry the stage forces the vehicle
//     muted while the latent keeps the toggle's value; on
//     exit mutedValue IS that latent.
//   setActAsIf/actAsIfValue: issue
//     SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON. LEGACY configs only:
//     Off entry/steady write false (the pre-Phase-4
//     presentation — kept bit-for-bit; it never gated game
//     AI, which yields to any engaged siren: basis corrected
//     2026-11-07); the exit restore writes the live
//     engagement (true iff the siren is on at exit). Auto
//     stages write no ACT_AS_IF besides that exit restore.
//     DECLARED configs: the yield leg never sets this output
//     (see the yield rows below).
// The per-leg step (pure; Phase 4 split of the old bundle
// latch). For each leg independently:
//   pin >= 0 AND native available: the leg pins — the plan
//     writes the pin value (re-asserted every frame; the siren
//     itself is never written — engagement is not a leg).
//     EXCEPTION (amendment, 2026-11-07): a DECLARED config's
//     yield leg pins WITHOUT any write and without consulting
//     the native — the pin is the mod-internal effective
//     state, which exists whether or not the native does.
//   pin >= 0, native missing: the leg is INERT (fail-dark per
//     leg, §3.4) — no write, not pinned, no restore write.
//     (The mute leg in both formats, and the yield leg on
//     legacy configs; never a declared yield leg.)
//   pin < 0 (Auto): the leg does not pin. The MUTE leg
//     asserts the manual toggle's stored latent EVERY frame
//     (2026-11-08 reliability fix: the restore-only rule lost
//     the player's state whenever the game reset the flag
//     under a running siren — the toggle now governs any
//     unforced stage outright; the pin-lift restore is the
//     same write, no longer a special frame). The YIELD leg
//     carries its one restore write — ACT_AS_IF back to the
//     live engagement — exactly once, as before.
//   actAsIfOwed (in/out): a legacy pin's ACT_AS_IF write is
//     outstanding. The plan restores it exactly once — value
//     = the live engagement — on the first frame it is seen,
//     whatever the current demand or format (a declared stage
//     taking over from a legacy pin still cleans the write
//     up; cleanup of our own earlier write is not a pin).
//     On the legacy path yieldPinned and actAsIfOwed are the
//     same fact (a pin is a write); the flag earns its keep
//     across the format split, where a leg can hold with no
//     write outstanding.
DlsSirenPlan DlsSirenStep(int32_t mutePin, int32_t yieldPin,
                          bool mutePinned, bool yieldPinned,
                          bool manualMuted, bool sirenOn,
                          bool muteNativeOk, bool yieldNativeOk,
                          bool declaredFormat, bool actAsIfOwed) {
    DlsSirenPlan p;
    p.actAsIfOwed = actAsIfOwed;
    if (mutePin >= 0) {
        if (muteNativeOk) {
            p.setMuted = true;
            p.mutedValue = mutePin == 1;
            p.mutePinned = true;
        }
    } else if (muteNativeOk) {
        // Auto (unforced) leg: the manual toggle governs —
        // the plan asserts the stored manual state EVERY call
        // (2026-11-08 reliability fix), not only as the
        // one-time restore on the frame a pin lifts. The
        // game's side of the flag is a live input to its
        // audio gate, but vehicle creation / population
        // resets it to unmuted under a running siren, so a
        // one-shot write can be lost and never corrected;
        // re-asserting the player's own state is the
        // correction, and the pin-lift restore is now simply
        // this same write. mutePinned stays false: pin
        // bookkeeping remains pin-only.
        p.setMuted = true;
        p.mutedValue = manualMuted;
    }
    if (yieldPin >= 0) {
        if (declaredFormat) {
            // Internal-only hold: the leg pins the effective
            // state and writes nothing — not the pin value,
            // not on entry, not per frame. A legacy write
            // left outstanding on this vehicle is restored
            // once, here, then owed no more.
            p.yieldPinned = true;
            if (actAsIfOwed) {
                p.setActAsIf = true;
                p.actAsIfValue = sirenOn;
                p.actAsIfOwed = false;
            }
        } else if (yieldNativeOk) {
            p.setActAsIf = true;
            p.actAsIfValue = yieldPin == 1;
            p.yieldPinned = true;
            p.actAsIfOwed = true;
        } else {
            // Legacy inert leg (native missing): the old
            // table forgot the pin whole — no write, not
            // pinned, nothing owed. (Unreachable in practice:
            // availability is boot-probed and constant, so a
            // pin can only exist while the native stands.)
            p.actAsIfOwed = false;
        }
    } else {
        // The demand lifted: the leg unpins. Its restore
        // write exists only where a write is outstanding —
        // on the legacy path that is exactly the old
        // yieldPinned row (a legacy pin IS a write); a
        // declared hold owes nothing and restores nothing.
        p.yieldPinned = false;
        if (actAsIfOwed) {
            p.setActAsIf = true;
            p.actAsIfValue = sirenOn;
            p.actAsIfOwed = false;
        }
    }
    (void)mutePinned;   // both legs' next states are decided
    (void)yieldPinned;  // by the demand + owed rows above;
                        // the inputs survive for signature
                        // parity (and the shell's wasPinned
                        // edge reads the runtime's own fields,
                        // not the plan's)
    return p;
}
// The stations.txt state line's shape, composed in one
// place so the boot self-test can pin it exactly. sirenOn /
// audioOn are the NATIVE reads; actAsIf is the value this
// runtime last wrote (or synced to — on a DECLARED episode
// nothing is ever written, so it reads as the native
// engagement it syncs to); hasSirenOn is the EFFECTIVE state
// the MOD's own logic reads (never a game-AI state: the game
// yields on its own GetIsSirenOn read). On a legacy Off
// stage the expected line is sirenOn=1 audioOn=0 muted=1
// actAsIf=0 hasSirenOn=0: engaged and lit, silent, mod-off.
// A DECLARED muted / no-yield stage differs in exactly one
// field — actAsIf=1 (unpinned, native): the two formats'
// lines are told apart by it, and hasSirenOn=0 means the
// same mod-internal thing in both.
void DlsSirenStateLine(StrBuf& line, int32_t stage, bool sirenOn,
                       bool audioOn, bool mutedEff, bool actAsIf,
                       bool hasSirenOn, bool toggle,
                       bool stageOff) {
    line.Add("siren state: stage=");
    line.Num(stage);
    line.Add(" sirenOn=");
    line.Num(sirenOn ? 1 : 0);
    line.Add(" audioOn=");
    line.Num(audioOn ? 1 : 0);
    line.Add(" muted=");
    line.Num(mutedEff ? 1 : 0);
    line.Add(" actAsIf=");
    line.Num(actAsIf ? 1 : 0);
    line.Add(" hasSirenOn=");
    line.Num(hasSirenOn ? 1 : 0);
    line.Add(" toggle=");
    line.Num(toggle ? 1 : 0);
    line.Add(" owner=");
    line.Add(stageOff ? "stage-off" : "toggle");
}
// The rt line's identity, packed: every value the line prints
// about the runtime's outputs. The shell pushes the line only
// when this signature changes — a transition (stage entry,
// latch engage/release, a flip in the live siren/audio/toggle
// state) — never merely because the plan re-asserted the same
// writes for another frame (2026-10-25 lag fix: the old
// push-on-write filled stations.txt with identical lines and
// held the station log dirty on every frame of an Off stage).
uint32_t DlsSirenRtSignature(int32_t stage, bool stageOff,
                             bool latch, bool sirenOn,
                             bool audioOn, bool muted,
                             bool actAsIf, bool hasSirenOn,
                             bool toggle) {
    uint32_t s = uint32_t(stage + 2) & 7u;
    if (stageOff) s |= 1u << 3;
    if (latch) s |= 1u << 4;
    if (sirenOn) s |= 1u << 5;
    if (audioOn) s |= 1u << 6;
    if (muted) s |= 1u << 7;
    if (actAsIf) s |= 1u << 8;
    if (hasSirenOn) s |= 1u << 9;
    if (toggle) s |= 1u << 10;
    return s;
}
// The runtime shell (called from DlsTick after the backend
// sync): one isolated function owns the stage legs' mute +
// act-as-if behaviour (§2's corrected shape, Phase 4's per-leg
// split). `toggleMuted` IS the manual toggle's stored latent
// (the caller passes g_dlsMutedLatent itself) — since the
// 2026-11-08 reliability fix it is never re-derived from the
// live audio state: the shell used to overwrite it with
// !audioOn whenever the siren was engaged and unpinned, and
// a siren inside the game's random engagement delay reads
// audio-off while unmuted, corrupting the stored state the
// toggle flips. The native audioOn read survives below as
// EVIDENCE in the state lines only (it shows the flag's
// effect; it is no longer a state source). The pin state
// itself (g_dlsSirenRt) is declared with the key machinery
// above, where the effective-state helpers read it.
void DlsSirenTick(DlsInstance& in, bool driving, int32_t now,
                  bool& toggleMuted) {
    DlsSirenRt& rt = g_dlsSirenRt;
    const DlsMode* mode =
        (in.cfg && in.stage >= 0 && in.stage <= 8)
            ? &in.cfg->stages[in.stage]
            : nullptr;
    const bool stockStage =
        in.cfg && in.stage >= 0 && in.stage == in.cfg->stockStageNum;
    const bool declared = in.cfg && in.cfg->hasDecl;
    int32_t mutePin = -1, yieldPin = -1;
    DlsSirenDemand(mode, stockStage, mutePin, yieldPin);
    // Fail dark, PER LEG (§3.4 — a deliberate change from the
    // bundle's all-or-nothing gate): a pinned leg whose native
    // is missing is inert on its own leg only; above all there
    // is no fallback to disengaging (that fallback is what
    // killed the lights in the first build). Each miss is
    // logged once. The yield leg's miss is a LEGACY-only
    // concern (amendment, 2026-11-07): a declared yield leg
    // never consults the native — it holds the mod-internal
    // state, which exists whether the native does or not, so
    // there is no inert leg to log.
    if (mutePin >= 0 && !g_p2n.muteSirens && !rt.muteFailLogged) {
        rt.muteFailLogged = true;
        StrBuf line;
        line.Add("siren rt: SET_VEHICLE_HAS_MUTED_SIRENS "
                 "unavailable — stage mute= legs inert");
        DlsRtLogPush(line.buf);
    }
    if (!declared && yieldPin >= 0 && !g_p2n.actAsIfSiren &&
        !rt.actFailLogged) {
        rt.actFailLogged = true;
        StrBuf line;
        line.Add("siren rt: SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON "
                 "unavailable — stage yield= legs inert "
                 "(no disengage fallback)");
        DlsRtLogPush(line.buf);
    }
    if ((rt.mutePinned || rt.yieldPinned || rt.actAsIfOwed) &&
        rt.veh != in.veh) {
        // The pinned car was left behind: the pins die with
        // their binding (nothing is written to the new car by
        // the release — it was never pinned). An outstanding
        // legacy write dies with the binding too, exactly as
        // the pins always have (the game resets the flag on
        // its own AI cadence; it was never persistent state).
        rt.mutePinned = false;
        rt.yieldPinned = false;
        rt.yieldOff = false;
        rt.actAsIfOwed = false;
        rt.stage = -1;
        rt.stateLines = 0;
        rt.logSig = 0xFFFFFFFFu;  // the new binding's first
                                  // tick pushes its own line
        StrBuf line;
        line.Add("siren rt: pins dropped (vehicle change)");
        DlsRtLogPush(line.buf);
    }
    rt.veh = in.veh;
    const bool sirenOn = g_p2n.sirenState &&
                         VEHICLE::IS_VEHICLE_SIREN_ON(in.veh);
    const bool audioOn = sirenOn && g_p2n.sirenAudio &&
                         VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(in.veh);
    const bool wasPinned = rt.mutePinned || rt.yieldPinned;
    const DlsSirenPlan plan =
        DlsSirenStep(mutePin, yieldPin, rt.mutePinned,
                     rt.yieldPinned, toggleMuted, sirenOn,
                     g_p2n.muteSirens, g_p2n.actAsIfSiren,
                     declared, rt.actAsIfOwed);
    if (plan.mutePinned && !rt.mutePinned)
        rt.savedMuted = toggleMuted; // provenance for the log
    rt.mutePinned = plan.mutePinned;
    rt.yieldPinned = plan.yieldPinned;
    rt.actAsIfOwed = plan.actAsIfOwed;
    rt.muteValue = plan.mutePinned ? (mutePin == 1) : false;
    rt.yieldOff = plan.yieldPinned && yieldPin == 0;
    if (plan.setMuted && g_p2n.muteSirens) {
        // The write lands on the VEHICLE only: the toggle's
        // latent (toggleMuted) is the toggle's own state and
        // is never adopted from the stage — while pinned the
        // stage forces the vehicle; on Auto — the pin-lift
        // frame included — plan.mutedValue IS the toggle's
        // stored latent, asserted every frame.
        VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(in.veh,
                                              plan.mutedValue);
    }
    if (plan.setActAsIf && g_p2n.actAsIfSiren) {
        // The ACT_AS_IF write — reachable ONLY from a legacy
        // yield pin (its pin value, re-asserted) or from the
        // one restore of an outstanding legacy write (the
        // live engagement). A declared episode never plans
        // it: its yield leg holds the mod-internal state and
        // writes nothing, in either direction (amendment,
        // 2026-11-07 — the flag is additive-only in the game
        // and cannot stop traffic yielding to an engaged
        // siren). The siren system itself is never written
        // by this path.
        VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(
            in.veh, plan.actAsIfValue);
        rt.actAsIf = plan.actAsIfValue;
    }
    if (!plan.setActAsIf) rt.actAsIf = sirenOn;
    const bool hasSirenOn = DlsSirenApplyLatch(sirenOn, rt.yieldOff);
    const bool anyPinned = rt.mutePinned || rt.yieldPinned;
    // Transition-only logging (2026-10-25 lag fix): the writes
    // above re-assert every frame BY DESIGN, so the line
    // pushes only when its reported outputs change
    // (DlsSirenRtSignature); a steady stage pushes nothing,
    // and the 1 Hz state line below remains the steady-state
    // evidence. The pin-edge suffixes ride the same gate: a
    // pin bit is in the signature, so an edge always changes
    // it.
    const bool mutedShown =
        rt.mutePinned ? rt.muteValue : toggleMuted;
    const uint32_t sig = DlsSirenRtSignature(
        in.stage, anyPinned, rt.yieldPinned, sirenOn, audioOn,
        mutedShown, rt.actAsIf, hasSirenOn, toggleMuted);
    if (sig != rt.logSig) {
        rt.logSig = sig;
        StrBuf line;
        line.Add("siren rt: stage=");
        line.Num(in.stage);
        line.Add(anyPinned ? " pinned" : " auto");
        line.Add(" sirenOn=");
        line.Num(sirenOn ? 1 : 0);
        line.Add(" audioOn=");
        line.Num(audioOn ? 1 : 0);
        line.Add(" muted=");
        line.Num(mutedShown ? 1 : 0);
        line.Add(" actAsIf=");
        line.Num(rt.actAsIf ? 1 : 0);
        line.Add(" hasSirenOn=");
        line.Num(hasSirenOn ? 1 : 0);
        line.Add(" toggle=");
        line.Num(toggleMuted ? 1 : 0);
        line.Add(" owner=");
        line.Add(anyPinned ? "stage-off" : "toggle");
        line.Add(anyPinned && !wasPinned ? " pinned"
                 : !anyPinned && wasPinned ? " released"
                                           : "");
        DlsRtLogPush(line.buf);
        rt.stage = in.stage;
    }
    // The periodic state line (1 Hz, capped at 120 per stage
    // episode): the acceptance evidence — while a muted /
    // no-yield stage runs, the expected line is sirenOn=1
    // audioOn=0 muted=1 hasSirenOn=0 with owner=stage-off
    // (system engaged, lights burning, audio muted, the MOD's
    // effective state off); actAsIf tells the format apart —
    // 0 on a legacy episode (the pin write), 1 on a declared
    // one (unpinned, synced to the native engagement). On
    // Auto stages owner=toggle and muted is the toggle's own
    // state, so his log can tell who holds the siren on every
    // stage.
    if (rt.stateStage != in.stage) {
        rt.stateStage = in.stage;
        rt.stateLines = 0;
    }
    if ((rt.stateLines == 0 || now - rt.lastStateAt >= 1000) &&
        rt.stateLines < 120) {
        StrBuf line;
        DlsSirenStateLine(line, in.stage, sirenOn, audioOn,
                          mutedShown, rt.actAsIf, hasSirenOn,
                          toggleMuted, anyPinned);
        DlsRtLogPush(line.buf);
        rt.lastStateAt = now;
        ++rt.stateLines;
        rt.stage = in.stage;
    }
    (void)driving;
}

// ----- ELS-way tone selection (2026-11-09) -------------------------------------
// The model (PC-TONE-MODELS-2026-11-09.md §3; probe verdict
// HOLD-OK, sirenprobe d1840591, his ears confirming P1 =
// priority and P2 = yelp): this plugin plays NO sound and
// never mutes the game's voice. The Sapphire pack feeds each
// car's own siren set; this runtime selects the tone by
// working the game's own siren state machine through its
// real inputs — the audio entity's player-horn bit and the
// vehicle's sequential-press counter — the same validated
// in-process surface family as the siren block at veh+0x1230.
//   Wail     = surface released: the machine rests at SLOW
//              and plays the car's own wail.
//   Yelp     = counter written 1 once, horn bit held: the
//              FAST loop is created on the FAST (yelp) child.
//   Priority = counter written 0 once, horn bit held: the
//              FAST loop is created on the WARNING child.
// The child is picked at FAST loop CREATION only, so moving
// between bursts first releases (the loop falls to SLOW) and
// re-enters on the new counter — the shell below sequences
// that; the pure step (DlsToneStep, dls.h) decides only the
// selection and the surface action owed.
// RE-ENTRY FIX (2026-11-09, hardware conviction on f0a6c370
// + his stations_4_nkyg.txt): the first shell waited on any
// non-FAST state read and wrote the counter once — the
// stations ring was perfect (every burst-enter on the right
// counter) yet yelp/priority sounded the same most of the
// time, sometimes working: the re-entry landed on
// transitions the audio update never acted on (StopAndForget
// is asynchronous; the state variable alone, read as "not
// FAST", does not prove the loop was recreated), and a lone
// counter write could be disturbed before the creation
// pass read it. The sequenced entry now is: a burst-to-
// burst step releases WITHOUT restoring the counter and
// waits until m_SirenState is OBSERVED == SLOW (the
// machine's own confirmation the FAST loop is gone; a
// 1000 ms cap degrades to entering anyway, logged, never a
// hang); the entry writes the counter and then HOLDS it
// written — re-written every tick — until the state is
// observed == FAST, so the creation pass, whenever it
// runs, reads the pick this step made; the burst deadline
// runs from the entry, not the step, so the wait never
// eats the burst. The wait decision is the pure
// DlsToneReenter* family (dls.h), host-covered.
// The horn bit's clearer is the game's own StopHorn, called
// every frame the physical L3 is idle: it stomps the bit
// between writes (the probe's samples read it back 0 in
// 37/38 samples), and re-asserting it EVERY tick from this
// runtime is what holds FAST — hardware-proven over two
// 5-second holds with zero dropouts. At the counter's TRUE
// address (0x1356, see the offsets note below) the game's
// creation reset DOES fire — the field is zeroed right
// after the creation pass reads it — so the hold may
// rewrite the entry value for a tick or two after creation;
// that is harmless, and the counter is still restored to 0
// at release so vanilla L3 behaviour stays stock. L3 is
// READ by this section since the 2026-11-14 horn-hold order
// (control 86, level only, through the pullover's
// StopHornDown — never disabled, never sampled for the
// game: the game still owns the control); if he holds L3
// mid-burst the game and the burst assert the same bit —
// harmless. The hold's own writes are the tone section's:
// the bit every tick and the counter pick for the HOLD
// tone every tick (the contrast tone, 2026-11-15 — Yelp,
// unless the selection is already a yelp, when it sounds
// Priority — DlsToneHoldTone), so a FAST loop created
// during the hold is born on the hold tone's child, not on
// the stale sequential-press count the game's release
// handler left behind. The press edge only OPENS the
// hold's window (arm delay, his order 2026-11-15): the
// hold arms 500 ms past the edge (kDlsToneHoldArmMs, the
// game's vanilla tap window), and the arm fires the tap's
// own re-entry for the hold tone, so a loop already
// playing on the selection's child falls and is re-created
// on the hold child (a counter write alone cannot move a
// live loop — the child is picked at creation only). A
// press released before the delay never arms at all — no
// hold tone, no re-entry, no sustain writes — and the
// release is a pure vanilla tap. A burst whose deadline
// passes mid-hold sustains until the release edge
// (DlsToneTick), and the release edge resets the selection
// to Wail through DlsToneReset.
// The siren-off and stand-down releases are GATED since
// 2026-11-15 (DlsToneOffResetStep): with the siren off the
// mod owns nothing on the horn path, and the old
// unconditional per-tick release cleared the horn bit on
// every tick while he honked — UpdateSiren's OFF case
// killed the police horn sound on each clear and the input
// layer re-created it the next frame, so the horn
// restarted over and over (his "played twice"). The gate
// fires the release once, on the transition, and never
// while the horn is held. (The siren-off reset predates
// the 2026-11-14 L3 build byte-for-byte — the L3 order is
// what put the horn under test and exposed it, not what
// introduced it.)
// Offsets (build 2699, binary-evidenced in
// SIREN-SURFACE-PROBE-2026-11-09.md; the counter corrected
// by COUNTER-OFFSET-REDERIVATION-2026-11-09.md): the audio
// entity pointer reuses the pin's kDlsPinVehAudioPtrOff
// (veh+0x860, production-proven); m_Vehicle back-pointer
// ent+0x6c8; m_HornSound ent+0x648; the horn bit is bit 1 of
// the u16 at ent+0x838; m_SirenState (u32: 0 OFF / 1 SLOW /
// 2 FAST / 3 WARNING) ent+0xd70; the press counter (u8)
// veh+0x1356 — the game's two sites (FAST creation and the
// input-layer writer) address it as [veh+0x830 + 0xb26]
// because 0x1356 exceeds the ARM64 byte-access immediate
// range; 0xb26 alone is a dead byte no siren code reads
// (the f0a6c370 / 2d7f62fa defect — the picks were written
// there, truthful in the logs, never seen by the game).
// Memory access reuses this file's existing stack — the
// guid-pool resolver (DlsPinResolveVeh) and the svc query
// discipline (DmReadable / DmQueryRange) — no second stack.
constexpr uint64_t kDlsToneEntVehicleOff = 0x6c8;
constexpr uint64_t kDlsToneEntHornSoundOff = 0x648;
constexpr uint64_t kDlsToneEntHornBitsOff = 0x838;
constexpr uint64_t kDlsToneEntStateOff = 0xd70;
constexpr uint64_t kDlsToneVehCounterOff = 0x1356;
constexpr int32_t kDlsToneHornBit = 1;
// The siren set (5-tone re-point, 2026-11-15 — the
// module walk's layout, CORRECTED 2026-11-15: the
// unpacked-only read was the cycle failure, see
// DlsToneResolveSet): audSoundSet at ent+0xB0 is
// { const SoundSet* m_Data; u32 m_NameHash }; the SoundSet
// holds numSounds (u32) and Sounds[] entries { Name u32,
// Sound u32 } (8 bytes), sorted by Name and
// binary-searched by Find. The struct is packed in the
// REL blob (numSounds +5, Sounds[] +9) but SPU_ONLY
// means the packed attribute does NOT apply on Switch,
// so the runtime layout may be either — the resolve
// reads both counts and lets 9/11 decide (module-v893's
// shape, hardware-proven there). The re-point writes a
// copied Sound value into the FAST entry's Sound field —
// never a hardcoded hash for the value, only the item
// NAMES below (the game source's own ATSTRINGHASH values).
constexpr uint64_t kDlsToneEntSetOff = 0xb0;
constexpr uint64_t kDlsToneSetNumOff = 8;
constexpr uint64_t kDlsToneSetSoundsOff = 12;
constexpr uint64_t kDlsToneSetNumOffPacked = 5;
constexpr uint64_t kDlsToneSetSoundsOffPacked = 9;
constexpr uint64_t kDlsToneSetEntrySize = 8;
constexpr uint32_t kDlsToneSetFastHash = 0x64b8047eu;
constexpr uint32_t kDlsToneSetExtra1Hash = 0xefcc1783u;
constexpr uint32_t kDlsToneSetExtra2Hash = 0x22c37d71u;
constexpr uint32_t kDlsToneSetHornFastHash = 0xcb4a8157u;
constexpr uint32_t kDlsToneSetHornSlowHash = 0xd91c6c0fu;

DlsTonePlan DlsToneStep(int32_t tone, int32_t ev) {
    DlsTonePlan p;
    p.tone = tone;
    if (ev == kDlsToneEvTap) {
        if (tone == kDlsToneWail) {
            // Rest -> rest: Wail 2 is a FAST loop held with
            // NO deadline (enterBurst, noDeadline) on the
            // stock FAST child (counter 1, SIREN_2).
            p.tone = kDlsToneWail2;
            p.enterBurst = true;
            p.noDeadline = true;
            p.counter = 1;  // FAST (Wail 2) child at creation
            p.burstMs = 0;
        } else if (tone == kDlsToneWail2) {
            p.tone = kDlsToneYelp;
            p.release = true;  // the playing FAST loop must
            p.enterBurst = true;  // fall and be re-created
            p.counter = 1;     // FAST child at creation; the
            p.burstMs = kDlsToneYelpMs;  // yelp sound is the
                               // set re-point, not the counter
        } else if (tone == kDlsToneYelp) {
            p.tone = kDlsToneYelp2;
            p.release = true;
            p.enterBurst = true;
            p.counter = 1;     // FAST child again; Yelp 2 is
            p.burstMs = kDlsToneYelp2Ms;  // the EXTRA2
                               // re-point of the same child
        } else if (tone == kDlsToneYelp2) {
            p.tone = kDlsTonePriority;
            p.release = true;  // the playing FAST loop must
            p.enterBurst = true;  // fall and be re-created
            p.counter = 0;     // on the WARNING (priority)
            p.burstMs = kDlsTonePriorityMs;  // child
        } else {
            // Priority (or any out-of-range selection): the
            // cycle wraps to Wail — a plain release.
            p.tone = kDlsToneWail;
            p.release = true;
        }
    } else if (ev == kDlsToneEvExpired ||
               ev == kDlsToneEvReset) {
        if (tone != kDlsToneWail) p.release = true;
        p.tone = kDlsToneWail;
    }
    // Any other event value is no event: the selection
    // persists untouched. Stage changes carry no tone event
    // at all — that absence IS the persist rule.
    return p;
}

uint8_t DlsToneCounterForTone(int32_t tone) {
    switch (tone) {
        case kDlsTonePriority: return 0;  // WARNING child
        default: return 1;  // Wail, Wail 2, Yelp, Yelp 2:
                            // the FAST child. The three
                            // FAST-child tones are told apart
                            // by the set re-point, never the
                            // counter — the stock mux has no
                            // other branch (see dls.h).
    }
}

// The L3 hold's contrast tone (pure; his order,
// 2026-11-15): Yelp, unless the selection is already a
// yelp — then Priority. The hold always sounds different
// from the selection, at every tone, using only the
// game's own machine inputs: Yelp is the Yelp tap's own
// write (counter 1 + EXTRA1 in the FAST slot), Priority
// is counter 0 to the WARNING child.
int32_t DlsToneHoldTone(int32_t tone) {
    switch (tone) {
        case kDlsToneYelp:
        case kDlsToneYelp2:
            return kDlsTonePriority;
        default:
            return kDlsToneYelp;
    }
}

// The L3 hold arm delay (pure; his order, 2026-11-15):
// the hold arms only once the press has lasted
// kDlsToneHoldArmMs — the game's own vanilla tap window
// (HistoryPressed(500)). An already-armed press never
// re-arms: the arm is one shot per press.
bool DlsToneHoldArmStep(int32_t heldMs, bool armed) {
    return !armed && heldMs >= kDlsToneHoldArmMs;
}

uint32_t DlsToneFastValue(int32_t tone, uint32_t origFast,
                         uint32_t yelp, uint32_t yelpB) {
    if (tone == kDlsToneWail2) return origFast;
    if (tone == kDlsToneYelp) return yelp;
    if (tone == kDlsToneYelp2) return yelpB;
    return kDlsToneFastNoWrite;
}

bool DlsToneOffResetStep(bool live, bool hornHeld) {
    return live && !hornHeld;
}

DlsMuteTapPlan DlsMuteTapStep(bool muted, int32_t tone) {
    DlsMuteTapPlan p;
    // Muted: the tap is the unmute — the selection does
    // not step, it resets to Wail, from any tone. Unmuted:
    // no opinion; the caller runs the ordinary cycle step.
    p.unmute = muted;
    p.tone = muted ? kDlsToneWail : tone;
    return p;
}

bool DlsToneMutedEff(bool mutePinned, bool muteValue,
                     bool manualMuted) {
    // The pin governs while it holds the car — forced on
    // AND forced off alike (the tri-state precedence:
    // config force over manual Auto). Unpinned, the manual
    // latent is the mute. The same resolution the siren
    // runtime prints as muted= in its state lines
    // (DlsSirenTick's mutedShown).
    return mutePinned ? muteValue : manualMuted;
}

DlsToneMutePlan DlsToneMuteStep(bool mutedEff, int32_t tone,
                                bool asserting, bool pending) {
    DlsToneMutePlan p;
    // Mute wins over every tone state: a live selection, a
    // sounding burst (asserting) and an entry in flight
    // (pending — a tap's arm or a re-entry wait) all cancel
    // under the mute. At rest (Wail, nothing asserting or
    // pending) there is nothing to silence and the gate
    // stays out of the way.
    p.cancel = mutedEff &&
               (tone != kDlsToneWail || asserting || pending);
    return p;
}

DlsToneReenter DlsToneReenterArm(DlsToneReenter w,
                                 int32_t counter,
                                 int32_t burstMs,
                                 bool waitForSlow) {
    w.counter = counter;
    w.burstMs = burstMs;
    // A wait already in progress continues across a
    // retarget: the fall it watches for is the old loop's,
    // whichever tone the entry will start.
    w.waiting = w.waiting || waitForSlow;
    return w;
}

DlsToneReenter DlsToneReenterCancel(DlsToneReenter w) {
    w.waiting = false;
    return w;
}

DlsToneReenterPlan DlsToneReenterTick(DlsToneReenter w,
                                      uint32_t state,
                                      int32_t elapsedMs) {
    DlsToneReenterPlan p;
    if (!w.waiting) return p;
    if (state == 1) {
        // Observed SLOW: the machine itself confirms the
        // FAST loop is gone — the only fall that counts.
        p.enter = true;
        p.sawSlow = true;
    } else if (elapsedMs >= kDlsToneReenterTimeoutMs) {
        // Degrade, never hang: enter on the pre-fix
        // behaviour and let the log say so.
        p.enter = true;
        p.timeout = true;
    }
    return p;
}

const char* DlsToneName(int32_t tone) {
    switch (tone) {
        case kDlsToneWail2: return "Wail 2";
        case kDlsToneYelp: return "Yelp";
        case kDlsToneYelp2: return "Yelp 2";
        case kDlsTonePriority: return "Priority";
        default: return "Wail";
    }
}

struct DlsToneRt {
    int32_t tone = kDlsToneWail;  // the selection (pure-step
                                  // state; Wail at rest)
    Vehicle veh = 0;         // vehicle the binding belongs to
    uint64_t vehPtr = 0;     // resolved CVehicle*
    uint64_t audio = 0;      // resolved audVehicleAudioEntity*
    bool validated = false;  // the probe chain passed for veh
    bool inert = false;      // validation failed for veh: no
                             // writes, no re-try until the
                             // vehicle changes (one log line)
    bool asserting = false;  // a burst is live: the horn bit
                             // is re-asserted every sounding
                             // tick
    bool pending = false;    // a burst entry is owed (its
                             // counter/burst ride in reenter)
    DlsToneReenter reenter;  // the pending entry's counter +
                             // burst, and the SLOW-observation
                             // wait gating it (burst-to-burst)
    int32_t waitSince = 0;   // game-clock ms the current
                             // re-entry wait began (set only
                             // on the not-waiting -> waiting
                             // transition, so a retarget
                             // continues the same wait)
    bool counterHold = false;  // an entry has begun and the
                             // counter is being held written
                             // until the state is observed
                             // FAST (the creation pass reads
                             // the held value)
    int32_t deadline = 0;    // game-clock ms the live burst
                             // reverts to Wail — set at ENTRY
                             // (runs through mute gaps)
    bool deadlineLive = false;  // an entered burst has a
                             // running deadline (false for a
                             // rest-tone entry: Wail 2 never
                             // expires)
    bool l3Held = false;     // physical L3 (control 86) on
                             // the last tone tick — the horn
                             // hold / release edge. The
                             // button's own state: it is NOT
                             // reset by vehicle changes (the
                             // hand does not move with the
                             // car), only by the next read.
    int32_t l3PressAt = 0;   // game-clock ms the live path
                             // last saw an L3 press edge —
                             // the hold arm delay's origin.
                             // Set only in the live path, so
                             // a press that began while the
                             // context was dead (out of the
                             // seat, siren off) never opens
                             // an arm window for this press.
    bool l3PressLive = false;  // the live path saw this
                             // press's edge. Gates the arm
                             // check: without it a stale
                             // timestamp from an older press
                             // could arm a hold that was
                             // never pressed in this context.
    bool l3Armed = false;    // the hold has been armed for
                             // this press (one shot per
                             // press — the arm check never
                             // fires twice for one hold).
    int32_t holdTone = kDlsToneWail;  // tone the L3 hold
                             // sounds, captured at the press
                             // edge (the contrast tone for
                             // the selection then); it names
                             // the armed hold entry in the
                             // log lines. The hold block
                             // itself recomputes the contrast
                             // from the live selection each
                             // tick (DlsToneHoldTone), so a
                             // tap mid-hold retargets the
                             // hold's writes to the new
                             // selection.
    bool holdWait = false;   // the pending re-entry belongs
                             // to the L3 hold (not a tap):
                             // its wait is driven with the
                             // bit cleared (see DlsToneTick),
                             // and its entry / active lines
                             // name the hold tone, not the
                             // selection. Cleared when the
                             // entry is live (FAST observed),
                             // when a tap takes the entry
                             // over, and on every final
                             // release.
    // The siren set (5-tone re-point, 2026-11-15): resolved
    // once per vehicle binding by DlsToneResolveSet. The set
    // metadata is per set-name (shared across same-model
    // cars), so the FAST slot is restored on every final
    // release and on a vehicle change — never stranded.
    uint64_t setPtr = 0;     // SoundSet* (m_Data at ent+0xB0)
    uint64_t fastField = 0;  // address of the FAST entry's
                             // Sound u32 inside Sounds[]
    uint32_t origFastVal = 0;  // the FAST value as loaded
                             // (Wail 2's sound)
    uint32_t yelpVal = 0;    // the set's EXTRA1 value (Yelp;
                             // HORN_FAST on a v3.4 RPF)
    uint32_t yelpBVal = 0;   // the set's EXTRA2 value (Yelp 2;
                             // HORN_SLOW on a v3.4 RPF)
    bool setResolved = false;  // the set verified + snapshotted
    bool setHasYelps = false;  // yelp values found (else the
                             // yelps fall back to the stock
                             // FAST child, silently degraded)
    bool repointLive = false;  // the FAST slot currently holds
                             // a non-loaded value: a restore
                             // is owed on release
};
DlsToneRt g_dlsTone;

void DlsToneLog(const StrBuf& line) { DlsRtLogPush(line.buf); }

// Forward: the set resolve (defined below, beside the
// other tone writers) — Validate calls it.
bool DlsToneResolveSet(const char*& reason);

// The probe's validation chain (query-first, veh+0x1230
// discipline): every leg is a read; a single failure names
// its reason and no write is ever made on an unvalidated
// surface. The state leg is a RANGE check only (<= 3) — a
// freshly engaged or muted siren legitimately reads state 0
// (the probe v1/v2 lesson: UpdateSiren early-returns while
// muted and waits out its 350 ms startup gate), so no
// consistency-with-native leg exists here.
bool DlsToneValidate(Vehicle veh, const char*& reason) {
    DlsToneRt& rt = g_dlsTone;
    rt.vehPtr = 0;
    rt.audio = 0;
    if (!veh) {
        reason = "no vehicle";
        return false;
    }
    const uint64_t vehPtr = DlsPinResolveVeh(uint32_t(veh));
    if (!vehPtr) {
        reason = "entity resolve failed";
        return false;
    }
    if (!DmReadable(vehPtr + kDlsPinVehAudioPtrOff, 8)) {
        reason = "audio pointer unreadable";
        return false;
    }
    const uint64_t audio =
        DlsPinReadU64(vehPtr + kDlsPinVehAudioPtrOff);
    if (!audio) {
        reason = "audio entity null";
        return false;
    }
    if (!DmReadable(audio, 0xd80)) {
        reason = "entity span unreadable";
        return false;
    }
    if (DlsPinReadU64(audio + kDlsToneEntVehicleOff) != vehPtr) {
        reason = "back-pointer mismatch";
        return false;
    }
    if (DmReadU32(audio + kDlsToneEntStateOff) > 3) {
        reason = "siren state out of range";
        return false;
    }
    const uint64_t hs =
        DlsPinReadU64(audio + kDlsToneEntHornSoundOff);
    if (hs && !DmReadable(hs, 8)) {
        reason = "horn sound pointer implausible";
        return false;
    }
    rt.vehPtr = vehPtr;
    rt.audio = audio;
    if (!DlsToneResolveSet(reason)) return false;
    return true;
}
// The cheap per-tick re-check while driving the surface:
// span still mapped, back-pointer still ours, state still a
// state, set header still readable. A failure is a
// validation loss (the caller resets and the feature goes
// inert for this vehicle).
bool DlsToneSurfaceAlive() {
    DlsToneRt& rt = g_dlsTone;
    if (!rt.vehPtr || !rt.audio) return false;
    if (!DmReadable(rt.audio, 0xd80)) return false;
    if (DlsPinReadU64(rt.audio + kDlsToneEntVehicleOff) !=
        rt.vehPtr)
        return false;
    if (DmReadU32(rt.audio + kDlsToneEntStateOff) > 3)
        return false;
    if (rt.setResolved && !DmReadable(rt.setPtr, 16))
        return false;
    return true;
}
uint32_t DlsToneState() {
    return DmReadU32(g_dlsTone.audio + kDlsToneEntStateOff);
}
// The only two writes. Each is behind its own svc
// writability query and reports rejection, so a surface that
// moved mid-burst surfaces as a write failure, never a blind
// store (the probe's discipline).
bool DlsToneSetBit(bool on) {
    DlsToneRt& rt = g_dlsTone;
    if (!rt.audio) return false;
    const uint64_t a = rt.audio + kDlsToneEntHornBitsOff;
    if (!DmQueryRange(a, 2, true)) return false;
    volatile uint16_t* p =
        reinterpret_cast<volatile uint16_t*>(a);
    const uint16_t v = *p;
    *p = on ? uint16_t(v | (1u << kDlsToneHornBit))
            : uint16_t(v & ~(1u << kDlsToneHornBit));
    __asm__ volatile("" ::: "memory");
    return true;
}
bool DlsToneSetCounter(uint8_t n) {
    DlsToneRt& rt = g_dlsTone;
    if (!rt.vehPtr) return false;
    const uint64_t a = rt.vehPtr + kDlsToneVehCounterOff;
    if (!DmQueryRange(a, 1, true)) return false;
    *reinterpret_cast<volatile uint8_t*>(a) = n;
    __asm__ volatile("" ::: "memory");
    return true;
}
// Read the counter back (the burst-active log's evidence
// read): same surface, read-only query; an unreadable
// surface reports -1 rather than inventing a value.
int32_t DlsToneReadCounter() {
    DlsToneRt& rt = g_dlsTone;
    if (!rt.vehPtr) return -1;
    const uint64_t a = rt.vehPtr + kDlsToneVehCounterOff;
    if (!DmReadable(a, 1)) return -1;
    return int32_t(*reinterpret_cast<volatile uint8_t*>(a));
}
// Resolve the siren set for this vehicle (5-tone re-point,
// 2026-11-15 — the module walk's ResolveToneTarget,
// adapted to this file's query-first discipline, dual
// layout since the 2026-11-15 cycle fix): read the set
// pointer out of the audio entity, verify the SoundSet
// layout live (numSounds 9 or 11 read at BOTH the packed
// +5 and unpacked +8 offsets, FAST present in Sounds[] at
// the winning offset), and snapshot the FAST field
// address plus the loaded FAST value and the yelp
// values. The yelp values come from EXTRA1 / EXTRA2 when
// present, else the HORN_FAST / HORN_SLOW fallback (a v3.4
// RPF). A set with no yelp items at all does NOT fail
// validation — the yelps degrade to the stock FAST child
// (today's Yelp sound) and the fact is logged once per
// vehicle. A missing set, a wrong size, or a missing FAST
// item DOES fail: the tone surface is inert for this
// vehicle rather than writing blind. Called once per
// binding, from DlsToneValidate.
bool DlsToneResolveSet(const char*& reason) {
    DlsToneRt& rt = g_dlsTone;
    rt.setPtr = 0;
    rt.fastField = 0;
    rt.origFastVal = 0;
    rt.yelpVal = 0;
    rt.yelpBVal = 0;
    rt.setResolved = false;
    rt.setHasYelps = false;
    rt.repointLive = false;
    if (!rt.audio) {
        reason = "no audio entity";
        return false;
    }
    if (!DmReadable(rt.audio + kDlsToneEntSetOff, 8)) {
        reason = "siren set pointer unreadable";
        return false;
    }
    const uint64_t setData =
        DlsPinReadU64(rt.audio + kDlsToneEntSetOff);
    if (!setData) {
        reason = "no siren set";
        return false;
    }
    if (!DmReadable(setData, 0x100)) {
        reason = "siren set unreadable";
        return false;
    }
    // Layout, dual-read (2026-11-15 — the 5-tone cycle
    // failure, convicted from the module's own hardware
    // logs): the 5-tone build read numSounds ONLY at +8
    // (the unpacked C++ struct layout), but the loaded
    // SoundSet on this title is stored PACKED (the REL
    // blob layout: numSounds +5, Sounds[] +9 — the
    // v3.7 builder's parse_items reads the count at 5
    // and the items at 9). The +8 read on a packed set
    // returns the low 3 bytes of Sounds[0].Name over the
    // count's zero byte — 0xC37D7100 on the v3.7 ladder
    // sets (EXTRA2, 0x22C37D71, sorts first) — which
    // failed the 9/11 check, so validation failed, the
    // surface went inert, and every Down tap died in
    // DlsToneTap: no cycling at all. The module's logs
    // show both sides (siren_1_59be: +8 read fails with
    // exactly 3279778048; siren_2/3/4: the packed read
    // resolves numSounds=11). Try packed first, then
    // unpacked — whichever reads 9 or 11 wins, and the
    // matching Sounds offset is used for the scan
    // (module-v893's shape). A set matching NEITHER
    // fails with both values named, so the next
    // diagnosis is one line.
    const uint32_t nPacked =
        DmReadU32(setData + kDlsToneSetNumOffPacked);
    const uint32_t nUnpacked =
        DmReadU32(setData + kDlsToneSetNumOff);
    uint32_t num = 0;
    uint64_t soundsOff = 0;
    if (nPacked == 9 || nPacked == 11) {
        num = nPacked;
        soundsOff = kDlsToneSetSoundsOffPacked;
    } else if (nUnpacked == 9 || nUnpacked == 11) {
        num = nUnpacked;
        soundsOff = kDlsToneSetSoundsOff;
    }
    if (!num) {
        reason = "siren set size not 9/11 (packed/unpacked)";
        return false;
    }
    if (!DmReadable(setData + soundsOff,
                    uint64_t(num) * kDlsToneSetEntrySize)) {
        reason = "siren set sounds unreadable";
        return false;
    }
    uint64_t fastField = 0, extra1Field = 0, extra2Field = 0;
    uint64_t hornFastField = 0, hornSlowField = 0;
    for (uint32_t i = 0; i < num; ++i) {
        const uint64_t e = setData + soundsOff +
                           uint64_t(i) * kDlsToneSetEntrySize;
        const uint32_t name = DmReadU32(e);
        if (name == kDlsToneSetFastHash) fastField = e + 4;
        else if (name == kDlsToneSetExtra1Hash) extra1Field = e + 4;
        else if (name == kDlsToneSetExtra2Hash) extra2Field = e + 4;
        else if (name == kDlsToneSetHornFastHash)
            hornFastField = e + 4;
        else if (name == kDlsToneSetHornSlowHash)
            hornSlowField = e + 4;
    }
    if (!fastField) {
        reason = "siren set missing FAST";
        return false;
    }
    const uint64_t yelpField =
        extra1Field ? extra1Field : hornFastField;
    const uint64_t yelpBField =
        extra2Field ? extra2Field : hornSlowField;
    rt.setPtr = setData;
    rt.fastField = fastField;
    rt.origFastVal = DmReadU32(fastField);
    rt.setResolved = true;
    if (yelpField && yelpBField) {
        // The FAST field must be writable or the re-point is
        // impossible: degrade the same way as a missing yelp
        // item, never fail the whole tone surface for it.
        if (DmQueryRange(fastField, 4, true)) {
            rt.yelpVal = DmReadU32(yelpField);
            rt.yelpBVal = DmReadU32(yelpBField);
            rt.setHasYelps = true;
        }
    }
    StrBuf line;
    line.Add("tone set resolved numSounds=");
    line.Num(int32_t(num));
    line.Add(soundsOff == kDlsToneSetSoundsOffPacked
                 ? " (packed)"
                 : " (unpacked)");
    line.Add(" FAST=");
    line.Hex(rt.origFastVal);
    if (rt.setHasYelps) {
        line.Add(extra1Field ? " EXTRA1=" : " HORN_FAST=");
        line.Hex(rt.yelpVal);
        line.Add(extra2Field ? " EXTRA2=" : " HORN_SLOW=");
        line.Hex(rt.yelpBVal);
    } else {
        line.Add(" no yelp items — yelps fall back to stock "
                 "FAST");
    }
    DlsToneLog(line);
    return true;
}
// Write a value into the set's FAST Sound field: only when
// it differs (a no-op re-point costs no write), validated
// by read-back. Returns false when the field is
// unwritable or the write did not stick — the caller logs
// and continues degraded, never fails inert for it.
bool DlsToneSetFastValue(uint32_t v) {
    DlsToneRt& rt = g_dlsTone;
    if (!rt.fastField) return false;
    if (DmReadU32(rt.fastField) == v) return true;
    uint32_t rb = 0;
    if (!DmWriteWord32(rt.fastField, v, rb)) return false;
    return rb == v;
}
// Point the FAST slot at the value the given tone needs
// (the pure DlsToneFastValue over the resolved copies), at
// a tone entry — BEFORE the ENTER phase settles, so the
// DRIVE creation reads the right value (the module walk's
// timing). A tone that needs no write leaves the slot
// alone; a failed write is logged once and the entry
// continues on the stock FAST child.
void DlsToneApplyFastForTone(int32_t tone) {
    DlsToneRt& rt = g_dlsTone;
    if (!rt.setResolved || !rt.setHasYelps) return;
    const uint32_t v = DlsToneFastValue(tone, rt.origFastVal,
                                        rt.yelpVal, rt.yelpBVal);
    if (v == kDlsToneFastNoWrite) return;
    if (!DlsToneSetFastValue(v)) {
        StrBuf line;
        line.Add("tone set: FAST write did not stick tone=");
        line.Add(DlsToneName(tone));
        DlsToneLog(line);
        return;
    }
    rt.repointLive = (v != rt.origFastVal);
}
// End any live burst for good: the bit cleared ONCE and
// the counter restored to 0, so the car is left exactly as
// vanilla L3 expects it; any pending entry, re-entry wait
// or counter hold dies with it. The set is restored too:
// a re-pointed FAST slot is put back to its loaded value
// here (the one funnel every final release passes
// through — expiry, reset, Wail-step, mute-tap, vehicle
// change, stand-down), so a re-point never outlives the
// burst that needed it. A restore that fails to stick
// leaves repointLive set, so the next release retries it.
// Safe to call in any state — the writes are individually
// guarded and the bookkeeping is idempotent.
void DlsToneRelease() {
    DlsToneRt& rt = g_dlsTone;
    if (rt.audio) DlsToneSetBit(false);
    if (rt.vehPtr) DlsToneSetCounter(0);
    if (rt.setResolved && rt.repointLive && rt.fastField) {
        if (DlsToneSetFastValue(rt.origFastVal))
            rt.repointLive = false;
    }
    rt.asserting = false;
    rt.pending = false;
    rt.counterHold = false;
    rt.deadlineLive = false;
    rt.l3PressLive = false;  // a final release ends the
    rt.l3Armed = false;      // hold's arm window too: a
                             // press from before the reset
                             // must not arm a hold after it
    rt.holdWait = false;  // a final release ends any hold:
    rt.holdTone = kDlsToneWail;  // the tone is Wail and the
                             // slot is restored above, so no
                             // hold entry survives this
    rt.reenter = DlsToneReenterCancel(rt.reenter);
}
// A burst-to-burst step's release — NOT a final release:
// the bit is cleared once and the assertion stops, but the
// counter is deliberately NOT restored (the re-entry writes
// it next, and the ordering stays provably entry-last) and
// the pending entry / wait bookkeeping is the caller's.
// The set is NOT restored here either: the next tone's
// re-point is written at the tap that armed this release,
// and it overwrites the slot before the new entry's
// creation reads it.
void DlsToneStepRelease() {
    DlsToneRt& rt = g_dlsTone;
    if (rt.audio) DlsToneSetBit(false);
    rt.asserting = false;
    rt.counterHold = false;
}
// Selection back to Wail with a release if a burst was live
// (the pure step's reset row); logged only when something
// actually changed — a standing Wail resets silently.
void DlsToneReset(const char* reason) {
    DlsToneRt& rt = g_dlsTone;
    const bool active = rt.tone != kDlsToneWail ||
                        rt.asserting || rt.pending;
    const DlsTonePlan plan = DlsToneStep(rt.tone, kDlsToneEvReset);
    rt.tone = plan.tone;
    DlsToneRelease();
    if (active) {
        StrBuf line;
        line.Add("tone reset (");
        line.Add(reason);
        line.Add(")");
        DlsToneLog(line);
    }
}
// A surface failure while bound: release, land on Wail, and
// go inert for this vehicle (no re-validation until the
// binding changes — one log line per vehicle, no spam).
void DlsToneFailInert(const char* reason) {
    DlsToneRt& rt = g_dlsTone;
    DlsToneRelease();
    rt.tone = kDlsToneWail;
    rt.validated = false;
    rt.inert = true;
    StrBuf line;
    line.Add("tone reset (");
    line.Add(reason);
    line.Add(")");
    DlsToneLog(line);
}
// The D-pad Down tap's firing (from the classifier in
// DlsTick): step the selection through the pure step and
// apply its surface bookkeeping — a step that ends a burst
// for good is a final release; a burst-to-burst step is a
// step-release (bit cleared, counter NOT restored) plus an
// armed, SLOW-gated re-entry. The entry writes themselves
// are the tick's. A tap outside the live context (no
// validated binding, stage OFF, siren not engaged) is
// inert: the selection is Wail there by the reset rules,
// and a step taken in silence would be reset by the next
// tick anyway.
void DlsToneTap(int32_t now) {
    DlsToneRt& rt = g_dlsTone;
    DlsInstance& in = g_dls;
    // The muted tap (his request, 2026-11-10): while the
    // MANUAL mute is on, the tap is the unmute, not a cycle
    // step — the latent flips through the hold's own firing
    // (DlsDleftFireHold, whose feed line is the action's one
    // line: the mute family's "Siren sound on"), and the
    // selection resets to Wail with the standard release if
    // a burst was somehow live. The decision is the pure
    // DlsMuteTapStep (dls.h). This branch stands ahead of
    // the surface gates below on purpose: the unmute is a
    // mute-family action, not a surface action — it owes
    // nothing to tone validation, and a car whose surface
    // went inert still unmutes on tap. The tone reset is
    // stations-logged, never feed-posted (one line total).
    if (g_dlsMutedLatent) {
        const DlsMuteTapPlan mp =
            DlsMuteTapStep(true, rt.tone);
        DlsDleftFireHold(in.veh);
        rt.tone = mp.tone;
        DlsToneRelease();
        StrBuf line;
        line.Add("muted tap: unmute, tone reset to Wail");
        DlsToneLog(line);
        return;
    }
    if (rt.veh != in.veh || !rt.validated || rt.inert) return;
    if (in.stage == kDlsStageOff) return;
    if (!(g_p2n.sirenState && VEHICLE::IS_VEHICLE_SIREN_ON(in.veh)))
        return;
    const DlsTonePlan plan = DlsToneStep(rt.tone, kDlsToneEvTap);
    rt.tone = plan.tone;
    if (plan.enterBurst) {
        // Point the FAST slot at this tone's sound NOW —
        // before the ENTER phase settles, so the DRIVE
        // creation reads the right value (the module
        // walk's timing). A rest tone writes the loaded
        // value back; a yelp writes its EXTRA value; a
        // tone that needs no write leaves the slot alone.
        // A failed write is logged inside and the entry
        // continues on the stock FAST child.
        DlsToneApplyFastForTone(plan.tone);
        // Live = a burst is asserted, mid-entry, or already
        // owed: stepping on from one with a release owed is
        // the burst-to-burst case, gated on observed SLOW.
        // A rest tone arms no deadline (burstMs 0 — the
        // entry reads it as "no deadline", never "now").
        const bool live = rt.asserting || rt.counterHold ||
                          rt.pending;
        const bool wasWaiting = rt.reenter.waiting;
        rt.reenter = DlsToneReenterArm(rt.reenter,
                                       plan.counter,
                                       plan.noDeadline
                                           ? 0
                                           : plan.burstMs,
                                       plan.release && live);
        if (plan.release) DlsToneStepRelease();
        if (rt.reenter.waiting && !wasWaiting)
            rt.waitSince = now;
        rt.pending = true;
        // The pending entry is the tap's now, not the
        // hold's: a hold in progress loses its entry to
        // the tap (the selection moved), and the hold
        // block's writes follow the new selection.
        rt.holdWait = false;
    } else if (plan.release) {
        // A step to Wail: the final release — it also
        // cancels any wait in progress (stay released).
        DlsToneRelease();
    }
    StrBuf feed;
    feed.Add("Tone: ");
    feed.Add(DlsToneName(rt.tone));
    NotifyTone(feed.buf);
    StrBuf line;
    line.Add("tone select tone=");
    line.Add(DlsToneName(rt.tone));
    if (plan.enterBurst) {
        line.Add(" counter=");
        line.Num(plan.counter);
        line.Add(" burst=");
        line.Num(plan.burstMs);
    }
    DlsToneLog(line);
}
// The per-frame tone driver (called from DlsTick's runtimes
// block, after DlsSirenTick). Owns the binding, validation,
// burst deadlines and the surface writes; the selection
// itself is DlsToneStep's. Stage changes are NOT an input —
// the selection and a live burst ride across them untouched.
void DlsToneTick(DlsInstance& in, bool driving, int32_t now) {
    DlsToneRt& rt = g_dlsTone;
    if (rt.veh != in.veh) {
        // The binding moved: release against the OLD binding
        // (its pointers are still rt's; the writes are
        // guarded) and start the new vehicle from Wail.
        if (rt.tone != kDlsToneWail || rt.asserting ||
            rt.pending) {
            DlsToneRelease();
            StrBuf line;
            line.Add("tone reset (vehicle change)");
            DlsToneLog(line);
        }
        rt.veh = in.veh;
        rt.vehPtr = 0;
        rt.audio = 0;
        rt.validated = false;
        rt.inert = false;
        rt.tone = kDlsToneWail;
        rt.asserting = false;
        rt.pending = false;
        rt.counterHold = false;
        rt.deadlineLive = false;
        rt.setPtr = 0;
        rt.fastField = 0;
        rt.origFastVal = 0;
        rt.yelpVal = 0;
        rt.yelpBVal = 0;
        rt.setResolved = false;
        rt.setHasYelps = false;
        rt.repointLive = false;
        rt.reenter.waiting = false;
        rt.l3PressAt = 0;
        rt.l3PressLive = false;  // a new binding means the
        rt.l3Armed = false;      // hold is re-armed only by
                                 // a fresh press in this car
        rt.holdTone = kDlsToneWail;
        rt.holdWait = false;
    }
    // The L3 edge (his order, 2026-11-14): read the physical
    // horn button every tick, in the live path and in the
    // early-return paths alike, so the edge can never go
    // stale — a release while the context was dead must not
    // fire as a phantom reset on the next live tick. The
    // ACTION lives below, past validation: only a live
    // context owns a reset (the early returns below reset
    // the tone through their own paths already).
    const bool l3Now = StopHornDown();
    const bool l3Released = rt.l3Held && !l3Now;
    const bool l3Pressed = l3Now && !rt.l3Held;
    rt.l3Held = l3Now;
    if (l3Released) {
        // The press is over: any un-armed hold dies with
        // it — a sub-500 ms press never armed, so there is
        // nothing to reset beyond the press state itself.
        // This runs at the top, in the live path and the
        // early-return paths alike, so the press state can
        // never go stale across a dead context. The release
        // edge below still resets the tone as today.
        rt.l3PressLive = false;
        rt.l3Armed = false;
    }
    if (!driving) {
        // Out of the driver's seat the burst cannot be held
        // (the probe's context rule): release and reset.
        DlsToneReset("not driving");
        return;
    }
    const bool sirenOn = g_p2n.sirenState &&
                         VEHICLE::IS_VEHICLE_SIREN_ON(in.veh);
    if (in.stage == kDlsStageOff || !sirenOn) {
        // The siren-off release (2026-11-15, the double-
        // honk): GATED, never per-tick. With the siren off
        // the mod owns nothing on the horn path — the game
        // does — so the old unconditional release cleared
        // the horn bit on every tick while he honked, and
        // UpdateSiren's OFF case killed the police horn
        // sound on each clear while the input layer
        // re-created it the next frame: the horn restarted
        // over and over. The gate fires the release once,
        // on the transition tick (live state goes idle in
        // the reset, so later ticks skip), and never while
        // the horn is held. The same gate guards the
        // runtime stand-down below. The gate is the pure
        // DlsToneOffResetStep (host-covered); the release
        // itself, the counter restore and the reset log are
        // unchanged.
        const bool live = rt.tone != kDlsToneWail ||
                          rt.asserting || rt.pending;
        if (DlsToneOffResetStep(live, l3Now))
            DlsToneReset("siren off");
        return;
    }
    if (rt.inert) return;
    if (!rt.validated) {
        const char* reason = "";
        if (DlsToneValidate(in.veh, reason)) {
            rt.validated = true;
            StrBuf line;
            line.Add("tone surface validated veh=");
            line.Hex64(rt.vehPtr);
            line.Add(" audio=");
            line.Hex64(rt.audio);
            DlsToneLog(line);
        } else {
            rt.inert = true;
            StrBuf line;
            line.Add("tone surface unvalidated: ");
            line.Add(reason);
            line.Add(" - tone selection inert for this "
                     "vehicle");
            DlsToneLog(line);
            return;
        }
    }
    if (!DlsToneSurfaceAlive()) {
        DlsToneFailInert("validation lost");
        return;
    }
    // Mute wins over every tone state (his report,
    // 2026-11-16: "if you are on an other tone than wail,
    // and you try to mute or cycle to a muted stage, you'll
    // still be able to hear the sound"). Both mute paths —
    // the manual hold-Down toggle and a stage's mute= pin —
    // land ONLY in the vehicle's muted flag (DlsDleftFireHold
    // / DlsSirenTick's plan write), and the game's siren
    // machine honours that flag in exactly one place: the
    // SLOW case stops on !isSirenOn (vehicleaudioentity.cpp,
    // UpdateSiren — isSirenOn folds in GetIsSirenAudioOn,
    // VehicleFlags.h:38, which the script mute flag gates).
    // The FAST case never reads it: FAST is left only when
    // the horn bit drops (:10161), and every non-Wail tone
    // is a FAST/WARNING child this tick holds up with its
    // own per-tick horn-bit assertion below — so a burst
    // sounded straight through any mute until its deadline,
    // and Wail 2 (no deadline) forever. The gate therefore
    // cancels the tone STATE, through the same full release
    // every other ending uses: bit cleared once, counter
    // restored, FAST slot restored, selection to Wail. The
    // cancelled burst cannot re-assert (nothing is asserting
    // or pending after the release, and this gate stands
    // ahead of every entry/assert block in the tick, so an
    // entry a tap arms under a stage pin dies on the first
    // tick before it can enter); a deadline can no longer
    // land audibly (expiry at Wail is the step's no-op, and
    // the release already happened here); and the siren
    // that remains is the SLOW loop the flag DOES gate —
    // silent while muted, Wail when the mute lifts. The
    // mute resolution is the runtime's own (the pin over
    // the latent, both directions), read from the siren
    // runtime's frame state — DlsTick runs DlsSirenTick
    // ahead of this tick on the same frame, so a stage
    // entered this frame cancels on this frame; the manual
    // toggle fires in the classifier ahead of both. The
    // decision is the pure DlsToneMuteStep over the pure
    // DlsToneMutedEff (host-covered).
    {
        const DlsToneMutePlan mp = DlsToneMuteStep(
            DlsToneMutedEff(g_dlsSirenRt.mutePinned,
                            g_dlsSirenRt.muteValue,
                            g_dlsMutedLatent),
            rt.tone, rt.asserting, rt.pending);
        if (mp.cancel) DlsToneReset("muted");
    }
    // The L3 release edge: the tone goes home (Wail) through
    // the existing reset path — the pure step's reset row, not
    // a counter write — so the release means "home tone"
    // whatever the ladder: the pending 5-tone ladder keeps
    // Wail as the home tone, and this line never names a
    // counter. A standing Wail resets silently; a live burst
    // or a pending entry is cancelled the same way a Down-tap
    // to Wail cancels it. The fall-through is safe: the reset
    // clears asserting, pending, the counter hold and the
    // re-entry wait, so every block below is inert on this
    // tick (and the hold block's l3Now is false by the edge
    // itself).
    if (l3Released) DlsToneReset("l3 release");
    // The L3 press edge (hold arm-delay, his order,
    // 2026-11-15): the edge only OPENS the hold's window
    // — the press timestamp is recorded and the hold arms
    // later, once the press has lasted kDlsToneHoldArmMs
    // (the game's 500 ms vanilla tap window). A press
    // released before that is a pure vanilla tap: the hold
    // never arms, so there is no hold tone, no re-entry,
    // no pending entry left behind. The press is recorded
    // here, in the live path only — a press that began
    // while the context was dead (out of the seat, siren
    // off) never opens a window for this press.
    if (l3Pressed) {
        rt.l3PressAt = now;
        rt.l3PressLive = true;
        rt.l3Armed = false;
    }
    // The arm (500 ms past the press edge): the hold
    // sounds the contrast tone for the selection then —
    // Yelp, unless the selection is already a yelp, when
    // it sounds Priority. The edge arms the tap's own
    // re-entry machinery for the hold tone (its counter,
    // no deadline — the hold sustains until release) with
    // the hold tone's FAST-slot value written first, so a
    // playing loop — if any — falls and is re-created on
    // the hold child, exactly as a tap step re-creates it.
    // A tap's entry already in flight is RETARGETED (the
    // re-entry arm's documented behaviour): the newest
    // input wins the sound, the selection is untouched,
    // and the release edge still resets to Wail. The
    // step-release here is the release the re-entry owes
    // — the bit is cleared once, and the wait below keeps
    // it clear while the hold is held (the game's input
    // layer re-sets it every frame while L3 is held, so a
    // single clear would be undone before the fall). The
    // arm is one shot per press (DlsToneHoldArmStep):
    // once armed, the check never fires again for this
    // hold, and the release edge above clears the arm
    // state. A release after an armed hold is past the
    // game's 500 ms window by construction, so the
    // vanilla siren toggle cannot fire on it
    // (HistoryPressed(500) reads the press edge, now
    // outside the window).
    if (l3Now && rt.l3PressLive &&
        DlsToneHoldArmStep(int32_t(now - rt.l3PressAt),
                           rt.l3Armed)) {
        rt.l3Armed = true;
        rt.holdTone = DlsToneHoldTone(rt.tone);
        DlsToneApplyFastForTone(rt.holdTone);
        const int32_t holdCounter =
            DlsToneCounterForTone(rt.holdTone);
        const bool wasWaiting = rt.reenter.waiting;
        rt.reenter = DlsToneReenterArm(rt.reenter, holdCounter,
                                       0, true);
        DlsToneStepRelease();
        if (rt.reenter.waiting && !wasWaiting)
            rt.waitSince = now;
        rt.pending = true;
        rt.holdWait = true;
        StrBuf line;
        line.Add("tone hold tone=");
        line.Add(DlsToneName(rt.holdTone));
        line.Add(" from=");
        line.Add(DlsToneName(rt.tone));
        line.Add(" armMs=");
        line.Num(int32_t(now - rt.l3PressAt));
        DlsToneLog(line);
    }
    // Burst expiry, on the game clock: the deadline is set
    // at ENTRY and runs through mute gaps, so a burst whose
    // time passes in a gap is already Wail when the sound
    // returns. Asserting is true exactly while an entered
    // burst lives — a pending entry or a re-entry wait has
    // no deadline yet (a step's wait never eats the burst).
    // The deadline does NOT fire while L3 is held: the
    // deadline is a duration, not a cut — while the physical
    // horn is held the burst sustains (the hold block below
    // keeps asserting the hold tone), and the release edge
    // above resets it. Without the deferral, a hold longer
    // than the burst would sound the stale child after the
    // mod's state moved to Wail while the game still held
    // the bit (the 2026-11-14 mid-hold divergence, found
    // in the code before this build).
    if (rt.asserting && rt.deadlineLive &&
        int32_t(now - rt.deadline) >= 0 && !l3Now) {
        const DlsTonePlan plan =
            DlsToneStep(rt.tone, kDlsToneEvExpired);
        rt.tone = plan.tone;
        if (plan.release) DlsToneRelease();
        StrBuf feed;
        feed.Add("Tone: ");
        feed.Add(DlsToneName(rt.tone));
        NotifyTone(feed.buf);
        StrBuf line;
        line.Add("tone revert (burst expired)");
        DlsToneLog(line);
        return;
    }
    const uint32_t state = DlsToneState();
    const bool audioOn =
        g_p2n.sirenAudio &&
        VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(in.veh);
    // Sounding: the machine is up (SLOW or FAST) or the audio
    // native says the voice is live. Nothing is asserted
    // while the siren is off, muted or not yet sounding —
    // during a mute gap the burst simply waits (its deadline
    // above keeps running).
    const bool sounding = audioOn || state == 1 || state == 2;
    if (rt.pending && rt.reenter.waiting) {
        // The re-entry wait: stay released until the
        // machine itself is observed back at SLOW (or the
        // cap degrades the wait to an immediate entry —
        // logged either way). Nothing else runs meanwhile
        // — EXCEPT, while the horn is physically held,
        // the wait's own bookkeeping: the game's input
        // layer re-sets the horn bit every frame while L3
        // is held (PlayVehicleHorn, ProcessSirenAndHorn),
        // so the release that opened this wait would be
        // undone before the fall if the bit were left
        // alone — the bit is cleared every wait tick, and
        // the pending entry's counter is held written so
        // any creation in the fall reads this entry's
        // pick, not a stale one. (A tap wait with L3 up
        // needs none of this: the game itself clears the
        // bit every frame via StopHorn.) The writes are
        // silent — a rejected write just lets the wait run
        // on to its cap, it never kills the surface.
        const DlsToneReenterPlan wp = DlsToneReenterTick(
            rt.reenter, state, int32_t(now - rt.waitSince));
        if (!wp.enter) {
            if (l3Now) {
                DlsToneSetBit(false);
                DlsToneSetCounter(uint8_t(rt.reenter.counter));
            }
            return;
        }
        rt.reenter.waiting = false;
        StrBuf line;
        if (rt.holdWait) {
            line.Add("tone hold reentry ");
        } else {
            line.Add("tone reentry ");
        }
        if (wp.sawSlow) {
            line.Add("sawSlow ms=");
            line.Num(int32_t(now - rt.waitSince));
        } else {
            line.Add("timeout");
        }
        DlsToneLog(line);
        // Fall through to the entry below (still sounding-
        // gated, like every entry).
    }
    if (rt.pending && !rt.reenter.waiting && sounding) {
        // Burst entry: the counter is written before the
        // first assert, so the FAST loop the assert creates
        // is born on the right child — and from here it is
        // HELD written (the counter-hold below) until the
        // state is observed FAST, so the creation pass
        // reads this step's pick whenever it runs. The
        // burst deadline starts now, at entry.
        if (!DlsToneSetCounter(uint8_t(rt.reenter.counter))) {
            DlsToneFailInert("write rejected");
            return;
        }
        rt.pending = false;
        rt.asserting = true;
        rt.counterHold = true;
        // A rest-tone entry arms no deadline (burstMs 0 —
        // Wail 2 asserts until the next tap or reset);
        // a burst entry's deadline runs from here.
        rt.deadlineLive = rt.reenter.burstMs > 0;
        if (rt.deadlineLive)
            rt.deadline = now + rt.reenter.burstMs;
        StrBuf line;
        if (rt.holdWait) {
            line.Add("tone hold enter tone=");
            line.Add(DlsToneName(rt.holdTone));
            line.Add(" from=");
            line.Add(DlsToneName(rt.tone));
        } else {
            line.Add("tone burst enter tone=");
            line.Add(DlsToneName(rt.tone));
        }
        line.Add(" counter=");
        line.Num(rt.reenter.counter);
        DlsToneLog(line);
    }
    if (rt.counterHold) {
        // Hold the pick: re-write the entry's counter every
        // tick until the machine is observed in FAST (the
        // loop creation reads it in that window). Nothing
        // may disturb the pick in between — not the game's
        // input layer, not a creation-side consume.
        // On the FAST-observed tick the counter is read back
        // BEFORE this tick's re-write: at the true address
        // the creation pass zeroes the field right after
        // reading the pick, so a consumed Yelp entry reads 0
        // there — the burst-active line's fingerprint that
        // 0x1356 is finally the live field. (Priority reads
        // 0 trivially: its pick IS 0.)
        const int32_t cntNow =
            state == 2 ? DlsToneReadCounter() : -1;
        if (!DlsToneSetCounter(uint8_t(rt.reenter.counter))) {
            DlsToneFailInert("write rejected");
            return;
        }
        if (state == 2) {
            rt.counterHold = false;
            StrBuf line;
            if (rt.holdWait) {
                line.Add("tone hold active tone=");
                line.Add(DlsToneName(rt.holdTone));
                line.Add(" from=");
                line.Add(DlsToneName(rt.tone));
            } else {
                line.Add("tone burst active tone=");
                line.Add(DlsToneName(rt.tone));
            }
            line.Add(" cntNow=");
            line.Num(cntNow);
            DlsToneLog(line);
            // The hold's entry is live: the wait's work is
            // done, and the hold tone is now the loop's
            // sound — the hold marker drops here so the
            // release path reads as the ordinary reset it
            // is. The hold block below keeps the hold
            // tone's counter + slot in place until then.
            rt.holdWait = false;
        }
    }
    if (rt.asserting && sounding) {
        // The hold itself: re-assert the horn bit every tick
        // against the game's per-frame StopHorn clear.
        if (!DlsToneSetBit(true)) {
            DlsToneFailInert("write rejected");
            return;
        }
    }
    if (rt.l3Armed && l3Now && sounding) {
        // The L3 horn hold — the CONTRAST tone (his order,
        // 2026-11-15), not the current tone: Yelp, unless
        // the selection is already a yelp, when it sounds
        // Priority (DlsToneHoldTone). The counter pick and
        // the FAST-slot value are the HOLD tone's: Yelp is
        // the Yelp tap's own write (counter 1 + EXTRA1 in
        // the slot), Priority is counter 0 to the WARNING
        // child. The release edge resets the selection to
        // Wail through the existing path, and that release
        // restores the slot to its loaded value.
        // ARM-GATED (2026-11-15, the hold arm delay): this
        // block runs only once the hold has armed (500 ms
        // past the press edge). Before that the mod writes
        // nothing on the hold path — the game owns the horn
        // outright (the vanilla horn, on whatever child
        // the counter + slot currently name) — so a short
        // press cannot blip the hold tone through this
        // block while the arm itself is still pending.
        // The slot value is re-applied every tick, not
        // just at the press edge: a Down tap mid-hold
        // restores the slot to its loaded value (its own
        // release), and the hold must keep its own value
        // in place for the whole hold, not just at the
        // edge. The write is silent and cheap —
        // DlsToneSetFastValue short-circuits when the
        // value is already in place, so this is a read +
        // compare per tick and a store only when the slot
        // was clobbered.
        const int32_t ht = DlsToneHoldTone(rt.tone);
        const uint32_t hv = DlsToneFastValue(ht, rt.origFastVal,
                                             rt.yelpVal,
                                             rt.yelpBVal);
        if (hv != kDlsToneFastNoWrite) DlsToneSetFastValue(hv);
        // The counter write is skipped while any entry is
        // in flight (a pending wait or a counter hold):
        // the entry's own counter owns the creation
        // window, and this block runs last in the tick, so
        // writing here would overwrite a tap entry's pick
        // (a tap mid-hold retargets the entry to its own
        // tone). The bit is still asserted every tick —
        // the hold sustains whatever loop is live.
        if (!rt.pending && !rt.counterHold) {
            if (!DlsToneSetCounter(DlsToneCounterForTone(ht))) {
                DlsToneFailInert("write rejected");
                return;
            }
        }
        if (!DlsToneSetBit(true)) {
            DlsToneFailInert("write rejected");
            return;
        }
    }
}
// The runtimes stand-down (DLS Off / scene owns the sync):
// release and reset, logged once when something was live —
// under the same gate as the siren-off path (2026-11-15):
// with the runtimes down the mod owns nothing on the horn
// path either, so a per-tick release would fight the
// game's horn the same way. The horn read is fresh here
// (this path runs instead of the tone tick, so the tick's
// edge read is stale). The !driving and vehicle-change
// releases are deliberately NOT gated: there the mod is
// detaching from a car it may have asserted on, and the
// bit must be left clean (a held horn there belongs to no
// car the player is in).
void DlsToneStandDown() {
    DlsToneRt& rt = g_dlsTone;
    const bool live = rt.tone != kDlsToneWail ||
                      rt.asserting || rt.pending;
    if (DlsToneOffResetStep(live, StopHornDown()))
        DlsToneReset("runtime off");
}
// The vehicle-gone detach: the car no longer exists, so
// there is nothing to release TO — the tone state is simply
// forgotten, with ONE exception: the siren set is shared
// game data, not per-vehicle memory, so a re-pointed FAST
// slot is restored first (guarded by the writability
// query — a dead set simply skips it) rather than stranded
// for every same-set car that follows.
void DlsToneForget() {
    DlsToneRt& rt = g_dlsTone;
    if (rt.setResolved && rt.repointLive && rt.fastField) {
        if (DlsToneSetFastValue(rt.origFastVal)) {
            rt.repointLive = false;
            StrBuf line;
            line.Add("tone set restored (vehicle gone)");
            DlsToneLog(line);
        }
    }
    rt.tone = kDlsToneWail;
    rt.asserting = false;
    rt.pending = false;
    rt.counterHold = false;
    rt.deadlineLive = false;
    rt.reenter.waiting = false;
    rt.holdTone = kDlsToneWail;
    rt.holdWait = false;
    rt.veh = 0;
    rt.vehPtr = 0;
    rt.audio = 0;
    rt.validated = false;
    rt.inert = false;
    rt.setPtr = 0;
    rt.fastField = 0;
    rt.origFastVal = 0;
    rt.yelpVal = 0;
    rt.yelpBVal = 0;
    rt.setResolved = false;
    rt.setHasYelps = false;
    rt.repointLive = false;
}

// ----- Phase 4: the breathe forcer ----------------------------------------------
// The runtime half of breathe= (SirenEditor format spec §5.4),
// ported from the editor's proven forcer (its forcer.cpp,
// Audit #3 + the on-foot hold): while the applied stage has
// Breathe Off, the game's own breathing modulation would keep
// breathing the stage's pattern — its sequencer stamps expire
// a lamp 100 s after its last on-step, and the breathing curve
// gates which lit lamps actually glow. The forcer drives the
// driven vehicle's sequencer buffer directly, once per frame,
// for every NON-member light: pattern bit set at the current
// beat -> both mask words all-ones and both timestamps at the
// game's own newest stamp; bit clear -> the expired stamp
// (fresh - 100 s). Steady members are never driven (the pin's
// steady look owns them through the table compose). When the
// forcer disengages it simply stops writing; the stamps age
// out under stock data — restore is graceful degradation,
// there is no snapshot to put back.
// The buffer is located through CVehicle::m_sirenData
// (veh + 0x1230; block base = payload - 0x10) with the
// editor's A2-F01 validation discipline: the slot read only
// after its range is proven; the payload's full 0x190 span
// proven readable, then writable, BY QUERY before any byte is
// read; only then the header gate (size 0x190, class word,
// self-address). Entity resolution reuses the pin's guid-pool
// family (DlsPinResolveVeh / DlsPinVehAlive above).
constexpr uint64_t kDlsForceVehSirenDataOff = 0x1230;
constexpr uint64_t kDlsForceBufBeatOff = 0x18;    // BeatNumber
constexpr uint64_t kDlsForceBufA1MaskOff = 0x54;  // A1 masks
constexpr uint64_t kDlsForceBufT1Off = 0xA4;      // T1 times
constexpr uint64_t kDlsForceBufA2MaskOff = 0xBC;  // A2 masks
constexpr uint64_t kDlsForceBufT2Off = 0x10C;     // T2 times
constexpr uint32_t kDlsForceExpireMs = 100000;
constexpr int32_t kDlsForceLocIntervalMs = 1000;
constexpr int32_t kDlsForceDiagNone = 0;
constexpr int32_t kDlsForceDiagNoEntity = 1;
constexpr int32_t kDlsForceDiagSirenPtr = 2;
constexpr int32_t kDlsForceDiagHeader = 5;
constexpr int32_t kDlsForceDiagNotWritable = 6;
constexpr int32_t kDlsForceDiagSirenOff = 7;
// The locate heartbeat (pure; the editor's EdForceLocStep):
// silent inside the first interval, then one line per
// interval, its form chosen by the failure kind.
constexpr int32_t kDlsForceLocWait = 0;
constexpr int32_t kDlsForceLocFormHeader = 1;
constexpr int32_t kDlsForceLocFormSirenPtr = 2;
constexpr int32_t kDlsForceLocFormNoEntity = 3;
constexpr int32_t kDlsForceLocFormNotWritable = 4;
int32_t DlsForceLocStep(int32_t kind, int32_t sinceOpenMs,
                        int32_t sinceLastMs) {
    if (sinceOpenMs < kDlsForceLocIntervalMs ||
        sinceLastMs < kDlsForceLocIntervalMs)
        return kDlsForceLocWait;
    switch (kind) {
        case kDlsForceDiagHeader: return kDlsForceLocFormHeader;
        case kDlsForceDiagSirenPtr: return kDlsForceLocFormSirenPtr;
        case kDlsForceDiagNoEntity: return kDlsForceLocFormNoEntity;
        case kDlsForceDiagNotWritable:
            return kDlsForceLocFormNotWritable;
        default: return kDlsForceLocWait;
    }
}
bool DlsForceCacheHit(uint64_t cacheBlock, uint64_t cacheVeh,
                      int32_t cacheId, uint64_t veh, int32_t id) {
    return cacheBlock != 0 && cacheVeh == veh && cacheId == id &&
           veh != 0;
}
bool DlsForceHeaderPlausible(uint64_t block, uint32_t h00,
                             uint32_t h04) {
    return block != 0 && h00 == uint32_t(block & 0xFFFFFFFFull) &&
           h04 == 0x190u;
}
// The per-frame decision (pure; the editor's EdForceDecide):
// no output while Breathe is On or the beat is not live; for
// each driven (non-member) lamp, the stamp is fresh when the
// lamp's composed step bit is set at the current beat, the
// expired stamp otherwise. seq words are the composed
// (game-convention) flash words of the applied stage.
void DlsForceDecide(const uint32_t seq[kDlsMaxLights],
                    uint32_t memberMask, bool breatheOff,
                    int32_t beat, uint32_t fresh,
                    DlsForcePlan& plan) {
    plan.driveMask = 0;
    for (int32_t i = 0; i < kDlsMaxLights; ++i) plan.stamp[i] = 0;
    if (!breatheOff || beat < 0) return;
    const uint32_t stepBit = 1u << uint32_t(31 - (beat % 32));
    for (int32_t i = 0; i < kDlsMaxLights; ++i) {
        if (memberMask & (1u << uint32_t(i))) continue;
        plan.driveMask |= 1u << uint32_t(i);
        plan.stamp[i] = (seq[i] & stepBit) ? fresh
                                           : fresh - kDlsForceExpireMs;
    }
}
struct DlsForceState {
    bool engaged = false;   // stamps written for (veh, id, stage)
    uint64_t block = 0;     // the engaged block
    int32_t diagKind = 0;   // last announced diagnosis
    uint64_t vehPtr = 0;    // resolved entity pointer
    uint32_t guid = 0;      // tracked vehicle handle
    const DlsCfg* cfg = nullptr; // tracked config
    int32_t stage = 0;      // tracked stage
    uint64_t cacheVeh = 0;  // validated-block cache, (veh, id)
    int32_t cacheId = 0;
    uint64_t cacheBlock = 0;
    bool huntOpen = false;  // a breathe-off locating period
    int32_t huntStartMs = 0;
    int32_t huntLastMs = 0;
    // The on-foot hold (the editor's Audit #3 hold): a
    // validated block kept stamping after the driving context
    // is lost, re-proven every frame.
    bool holdActive = false;
    uint32_t holdGuid = 0;
    Vehicle holdVeh = 0;
    uint64_t holdBlock = 0;
    int32_t holdId = 0;
    int32_t holdStage = 0;
};
DlsForceState g_dlsForce;
// The composed (game-convention) flash word of one light of a
// mode: the value DlsComposeLightWords writes to the table.
uint32_t DlsForceSeqWord(const DlsMode& mode, int32_t light) {
    uint32_t seq = 0;
    for (int32_t i = 0; i < mode.itemCount; ++i)
        if (mode.items[i].kind == kDlsSiren &&
            mode.items[i].id == light + 1)
            seq = mode.items[i].seq;
    return DlsBitReverse32(seq);
}
// The slot read (A2-F01): the pointer value is read only
// after its range is proven. No fallback chain: an unreadable
// slot is a dead end, not a detour.
bool DlsForceReadSirenSlot(uint64_t veh, uint64_t& payload) {
    payload = 0;
    if (!veh) return false;
    if (!DmReadable(veh + kDlsForceVehSirenDataOff, 8)) return false;
    payload = DlsPinReadU64(veh + kDlsForceVehSirenDataOff);
    return true;
}
// Full validation of a candidate payload, in the A2-F01
// order: the full span proven readable, then writable, BY
// QUERY — under those proofs the header words are read and
// gated. Returns a kDlsForceDiag* kind (None = validated).
int32_t DlsForceValidateBlock(uint64_t payload, uint64_t& block,
                              uint32_t& h00, uint32_t& h04,
                              uint32_t& h0C) {
    block = 0;
    h00 = h04 = h0C = 0;
    if (!payload || payload < 0x10) return kDlsForceDiagSirenPtr;
    const uint64_t base = payload - 0x10;
    if (!DmReadable(base, 0x190)) return kDlsForceDiagSirenPtr;
    if (!DmQueryRange(base, 0x190, true))
        return kDlsForceDiagNotWritable;
    h00 = DmReadU32(base + 0);
    h04 = DmReadU32(base + 4);
    h0C = DmReadU32(base + 0x0c);
    if (!DlsForceHeaderPlausible(base, h00, h04) ||
        h0C != 0x08000001u)
        return kDlsForceDiagHeader;
    block = base;
    return kDlsForceDiagNone;
}
// The cached block's full revalidation (A2-F01, incl. the F1
// drift half: the vehicle's m_sirenData must still name the
// cached block).
bool DlsForceValidateCachedBlock(uint64_t block, uint64_t vehPtr) {
    if (!block) return false;
    uint64_t cur = 0;
    if (!DlsForceReadSirenSlot(vehPtr, cur) || cur < 0x10 ||
        cur - 0x10 != block)
        return false;
    uint64_t b2 = 0;
    uint32_t h00 = 0, h04 = 0, h0C = 0;
    return DlsForceValidateBlock(cur, b2, h00, h04, h0C) ==
               kDlsForceDiagNone &&
           b2 == block;
}
void DlsForceDiag(int32_t kind, uint64_t block, uint64_t payload,
                  uint32_t h00, uint32_t h04, uint32_t h0C) {
    if (kind == g_dlsForce.diagKind) return;
    g_dlsForce.diagKind = kind;
    StrBuf line;
    switch (kind) {
        case kDlsForceDiagNoEntity:
            line.Add("force: no entity");
            break;
        case kDlsForceDiagSirenPtr:
            line.Add("force: siren pointer dead");
            break;
        case kDlsForceDiagHeader:
            line.Add("force: header mismatch ptr=");
            line.Hex64(payload);
            line.Add(" +00=");
            DlsPinHex8(line, h00);
            line.Add(" +04=");
            DlsPinHex8(line, h04);
            line.Add(" +0C=");
            DlsPinHex8(line, h0C);
            break;
        case kDlsForceDiagNotWritable:
            line.Add("force: block not writable");
            break;
        case kDlsForceDiagSirenOff:
            line.Add("force: validated buf=");
            line.Hex64(block);
            line.Add(" siren off");
            break;
        default:
            return;
    }
    DlsRtLogPush(line.buf);
}
void DlsForceHuntFail(int32_t kind, uint32_t h04, int32_t nowMs) {
    const int32_t form = DlsForceLocStep(
        kind, nowMs - g_dlsForce.huntStartMs,
        nowMs - g_dlsForce.huntLastMs);
    if (form == kDlsForceLocWait) return;
    StrBuf line;
    line.Add("force: locating (");
    switch (form) {
        case kDlsForceLocFormHeader:
            line.Add("+04=");
            DlsPinHex8(line, h04);
            break;
        case kDlsForceLocFormSirenPtr: line.Add("pointer"); break;
        case kDlsForceLocFormNoEntity: line.Add("no entity"); break;
        case kDlsForceLocFormNotWritable:
            line.Add("not writable");
            break;
        default: return;
    }
    line.Add(")");
    DlsRtLogPush(line.buf);
    g_dlsForce.huntLastMs = nowMs;
}
void DlsForceEndEngagement() {
    if (!g_dlsForce.engaged) return;
    StrBuf line;
    line.Add("force off");
    DlsRtLogPush(line.buf);
    g_dlsForce.engaged = false;
    g_dlsForce.block = 0;
}
// Stand-down on the SAME vehicle + config (Breathe flipped On,
// the applied stage stood down, the per-car OFF state, DLS
// Off): the stamps stop and the diagnostics re-arm, but the
// resolved pointer and a validated block cache are KEPT — the
// tick's pre-hunt maintains them while Breathe is On, so a
// flip back re-engages from the cache with no hunt window.
void DlsForceStandDown() {
    DlsForceEndEngagement();
    g_dlsForce.diagKind = 0;
    g_dlsForce.huntOpen = false;
    g_dlsForce.huntStartMs = 0;
    g_dlsForce.huntLastMs = 0;
}
void DlsForceHoldEnd(const char* reason); // below
// Full clear: the vehicle context itself is gone — the hold,
// the resolved pointer, the guid and any cached block all die
// with it.
void DlsForceClearAll() {
    if (g_dlsForce.holdActive) DlsForceHoldEnd("context gone");
    DlsForceEndEngagement();
    g_dlsForce.diagKind = 0;
    g_dlsForce.vehPtr = 0;
    g_dlsForce.guid = 0;
    g_dlsForce.cfg = nullptr;
    g_dlsForce.stage = 0;
    g_dlsForce.cacheVeh = 0;
    g_dlsForce.cacheId = 0;
    g_dlsForce.cacheBlock = 0;
    g_dlsForce.huntOpen = false;
    g_dlsForce.huntStartMs = 0;
    g_dlsForce.huntLastMs = 0;
}
void DlsForceStandDownAll() {
    DlsForceClearAll();
    DlsForceStandDown();
}
// The stamp frame: one validated block, one live beat — the
// forcer's write half, shared verbatim by the driving path
// and the on-foot hold so the two can never drift apart.
// fresh is the game's own newest stamp (the max over both
// time arrays); fresh == 0 means no lamp has ever been
// stamped and nothing is written this frame.
void DlsForceStampFrame(uint64_t block, const DlsMode& mode,
                        int32_t id, int32_t stage, int32_t beat) {
    volatile uint32_t* t1 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsForceBufT1Off);
    volatile uint32_t* t2 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsForceBufT2Off);
    uint32_t fresh = 0;
    for (int32_t i = 0; i < 20; ++i) {
        if (t1[i] > fresh) fresh = t1[i];
        if (t2[i] > fresh) fresh = t2[i];
    }
    if (!fresh) return;  // beat live but no stamp yet: transient
    uint32_t seq[kDlsMaxLights];
    uint32_t memberMask = 0;
    for (int32_t i = 0; i < kDlsMaxLights; ++i) {
        seq[i] = DlsForceSeqWord(mode, i);
        if (DlsSteadyMember(mode, i))
            memberMask |= 1u << uint32_t(i);
    }
    DlsForcePlan plan;
    DlsForceDecide(seq, memberMask, true, beat, fresh, plan);
    volatile uint32_t* a1 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsForceBufA1MaskOff);
    volatile uint32_t* a2 = reinterpret_cast<volatile uint32_t*>(
        block + kDlsForceBufA2MaskOff);
    for (int32_t i = 0; i < kDlsMaxLights; ++i) {
        if (!(plan.driveMask & (1u << uint32_t(i)))) continue;
        a1[i] = 0xFFFFFFFFu;
        t1[i] = plan.stamp[i];
        a2[i] = 0xFFFFFFFFu;
        t2[i] = plan.stamp[i];
    }
    __asm__ volatile("" ::: "memory");
    if (!g_dlsForce.engaged) {
        StrBuf line;
        line.Add("force on buf=");
        line.Hex64(block);
        line.Add(" setting=");
        line.Num(id);
        line.Add(" stage=");
        line.Num(stage);
        DlsRtLogPush(line.buf);
        g_dlsForce.engaged = true;
        g_dlsForce.block = block;
        g_dlsForce.diagKind = 0;
    }
}
// ----- the on-foot hold -----------------------------------------------------------
// Capture: the driving context was lost (the player stepped
// out) with the Breathe-Off want active for the tracked
// vehicle and a validated block cached for it. The hold takes
// its identity from the forcer's own state, never from the
// live instance (whose binding is already gone).
void DlsForceHoldCapture(const DlsMode& mode, int32_t id,
                         int32_t stage) {
    DlsForceState& f = g_dlsForce;
    f.holdActive = true;
    f.holdGuid = f.guid;
    f.holdVeh = Vehicle(f.guid);
    f.holdBlock = f.cacheBlock;
    f.holdId = id;
    f.holdStage = stage;
    (void)mode;
    StrBuf line;
    line.Add("force: hold buf=");
    line.Hex64(f.holdBlock);
    line.Add(" setting=");
    line.Num(id);
    line.Add(" stage=");
    line.Num(stage);
    DlsRtLogPush(line.buf);
}
void DlsForceHoldEnd(const char* reason) {
    DlsForceState& f = g_dlsForce;
    if (!f.holdActive) return;
    StrBuf line;
    line.Add("force: hold off (");
    line.Add(reason);
    line.Add(")");
    DlsRtLogPush(line.buf);
    f.holdActive = false;
    f.holdGuid = 0;
    f.holdVeh = 0;
    f.holdBlock = 0;
    f.holdId = 0;
    f.holdStage = 0;
    DlsForceEndEngagement();
}
// One on-foot frame of the hold. Trust is re-proven EVERY
// frame, in the A2-F01 order: the held vehicle still exists
// and resolves to the same instance; its m_sirenData still
// names the held block (drift ends the hold — there is NO
// re-locate onto a stranger); the block passes the full
// revalidation; the sirens still run (the native read on the
// held handle, plus the block's own beat sentinel). Only
// then does the shared stamp frame run, with the held stage's
// mode.
bool DlsForceHoldFrame(const DlsInstance& in) {
    DlsForceState& f = g_dlsForce;
    if (!in.cfg || in.cfg != f.cfg || in.stage != f.holdStage ||
        in.settingId != f.holdId) {
        DlsForceHoldEnd("want ended");
        return false;
    }
    const uint64_t veh = DlsPinResolveVeh(f.holdGuid);
    if (!veh) {
        DlsForceHoldEnd("gone");
        return false;
    }
    if (veh != f.vehPtr) {
        DlsForceHoldEnd("recycled");
        return false;
    }
    if (!DlsForceValidateCachedBlock(f.holdBlock, veh)) {
        DlsForceHoldEnd("block invalid");
        return false;
    }
    if (g_p2n.sirenState &&
        !VEHICLE::IS_VEHICLE_SIREN_ON(f.holdVeh)) {
        DlsForceHoldEnd("sirens off");
        return false;
    }
    const int32_t beat =
        int32_t(DmReadU32(f.holdBlock + kDlsForceBufBeatOff));
    if (beat < 0) {
        DlsForceHoldEnd("sirens off");
        return false;
    }
    DlsForceStampFrame(f.holdBlock, f.cfg->stages[f.holdStage],
                       f.holdId, f.holdStage, beat);
    return true;
}
// The tick's no-driving-context dispatch: an active hold
// governs (or ends); a fresh loss of context with the want
// active and a validated block cached captures one; anything
// else is the full clear. The capture never fires while the
// player drives anything.
void DlsForceNoContext(const DlsInstance& in, bool driving) {
    DlsForceState& f = g_dlsForce;
    if (f.holdActive) {
        if (driving) {
            DlsForceHoldEnd("in vehicle");
            DlsForceClearAll();
            return;
        }
        if (!DlsForceHoldFrame(in)) DlsForceClearAll();
        return;
    }
    const DlsMode* mode =
        (in.cfg && in.stage >= 0 && in.stage <= 8)
            ? &in.cfg->stages[in.stage]
            : nullptr;
    // The capture want is exactly DlsForceTick's in-vehicle
    // want (mode && !breatheOn && !stockStage): a stage the
    // forcer holds in the car is a stage the hold captures on
    // foot — the two must never diverge.
    const bool want =
        mode && !mode->breatheOn &&
        !(in.cfg->hasDecl && in.stage == in.cfg->stockStageNum);
    if (!driving && want && f.guid != 0 && f.vehPtr != 0 &&
        f.cacheBlock != 0 && f.cacheVeh == f.vehPtr &&
        f.cacheId == in.settingId && in.veh == Vehicle(f.guid)) {
        DlsForceHoldCapture(*mode, in.settingId, in.stage);
        if (!DlsForceHoldFrame(in)) DlsForceClearAll();
        return;
    }
    DlsForceClearAll();
}
// Per-frame forcer driver (called from DlsTick after the
// siren runtime). vehWant — the player drives the instance
// vehicle; want — vehWant plus the applied stage is Breathe
// Off and not the config's stock stage (a stock stage applies
// the snapshot restore: there is no authored pattern to
// hold). The locate/cache maintenance runs on vehWant alone
// (the pre-hunt: read-only, no stamp writes, no diagnostics
// while Breathe is On), so a validated block is usually
// already cached when a Breathe-Off stage becomes applied —
// engagement is then immediate, no hunt window at the flip.
void DlsForceTick(const DlsInstance& in, bool driving) {
    DlsForceState& f = g_dlsForce;
    const bool vehWant = driving && in.veh && in.cfg;
    if (!vehWant) {
        DlsForceNoContext(in, driving);
        return;
    }
    if (f.holdActive) DlsForceHoldEnd("in vehicle");
    const DlsMode* mode =
        (in.stage >= 0 && in.stage <= 8) ? &in.cfg->stages[in.stage]
                                         : nullptr;
    const bool stockStage =
        in.cfg->hasDecl && in.stage == in.cfg->stockStageNum;
    const bool want = mode && !mode->breatheOn && !stockStage;
    if (!want) DlsForceStandDown();
    const int32_t nowMs = MISC::GET_GAME_TIMER();
    const uint32_t guid = uint32_t(in.veh);
    if (guid != f.guid || in.cfg != f.cfg) {
        DlsForceEndEngagement();
        f.vehPtr = 0;
        f.guid = guid;
        f.cfg = in.cfg;
        f.diagKind = 0;
        f.cacheVeh = 0;
        f.cacheId = 0;
        f.cacheBlock = 0;
        f.huntStartMs = nowMs;
        f.huntLastMs = nowMs;
    }
    f.stage = in.stage;
    if (want && !f.engaged && !f.huntOpen) {
        f.huntOpen = true;
        f.huntStartMs = nowMs;
        f.huntLastMs = nowMs;
    }
    if (!f.vehPtr || !DlsPinVehAlive(f.vehPtr, guid)) {
        f.vehPtr = DlsPinResolveVeh(guid);
        if (!f.vehPtr) {
            if (want) {
                DlsForceEndEngagement();
                const int32_t prevKind = f.diagKind;
                DlsForceDiag(kDlsForceDiagNoEntity, 0, 0, 0, 0, 0);
                if (f.diagKind != prevKind) f.huntLastMs = nowMs;
                DlsForceHuntFail(kDlsForceDiagNoEntity, 0, nowMs);
            }
            return;
        }
    }
    uint64_t block = 0;
    if (DlsForceCacheHit(f.cacheBlock, f.cacheVeh, f.cacheId,
                         f.vehPtr, in.settingId)) {
        // A2-F01: a cache hit authorizes nothing by itself —
        // the cached block passes the full revalidation
        // (incl. the pointer-drift half) before it is
        // trusted; any failure drops the entry and falls
        // through to the fresh locate.
        if (DlsForceValidateCachedBlock(f.cacheBlock, f.vehPtr))
            block = f.cacheBlock;
        else
            f.cacheBlock = 0;
    }
    if (!block) {
        uint64_t payload = 0;
        uint32_t h00 = 0, h04 = 0, h0C = 0;
        int32_t kind = kDlsForceDiagSirenPtr;
        if (!DlsForceReadSirenSlot(f.vehPtr, payload) || !payload) {
            kind = kDlsForceDiagSirenPtr;
        } else {
            kind = DlsForceValidateBlock(payload, block, h00, h04,
                                         h0C);
        }
        if (kind != kDlsForceDiagNone) {
            f.cacheBlock = 0;
            if (want) {
                DlsForceEndEngagement();
                const int32_t prevKind = f.diagKind;
                DlsForceDiag(kind, 0, payload, h00, h04, h0C);
                if (f.diagKind != prevKind) f.huntLastMs = nowMs;
                DlsForceHuntFail(kind, h04, nowMs);
            }
            return;
        }
        f.cacheVeh = f.vehPtr;
        f.cacheId = in.settingId;
        f.cacheBlock = block;
    }
    f.huntOpen = false;
    if (!want) return; // pre-hunt only: cache warm, no writes
    if (f.engaged && block != f.block) DlsForceEndEngagement();
    const int32_t beat =
        int32_t(DmReadU32(block + kDlsForceBufBeatOff));
    if (beat < 0) {
        DlsForceEndEngagement();
        DlsForceDiag(kDlsForceDiagSirenOff, block, 0, 0, 0, 0);
        return;
    }
    DlsForceStampFrame(block, *mode, in.settingId, in.stage, beat);
}

// Entering DLS Off (the DlsTick edge: the menu flip itself,
// or the first bound tick of a boot that finds the setting
// off). The table side needs no code here: DlsMemSync called
// with active=false performs the full snapshot restore
// exactly once and then holds nothing — the Stage 3 path's
// own machinery, shared. What the sync does NOT own is the
// siren runtime's latch and the per-frame indicator drive:
//   - if a siren="off" stage latched this car, release it
//     exactly as a stage exit does (DlsSirenStep's Auto row:
//     the manual toggle's CURRENT latent back onto the
//     vehicle, and an ACT_AS_IF write left outstanding by a
//     legacy pin restored to the live engagement — a declared
//     hold wrote nothing, so it owes no restore) —
//     with DlsSirenTick stood down, nothing else would ever
//     release it, and the car must not stay muted or
//     mod-off into the stock regime;
//   - a stage-driven indicator pair left mid-pattern is
//     stood down the way DlsShutdownInstance stands it down.
// After this runs once, the Off branch of DlsTick writes
// nothing further to the car: no sync, no siren tick, no pin
// tick, no indicator stepping — the only surviving siren
// touch is the D-pad Left hold (the stock siren off).
void DlsOffEnterInstance(DlsInstance& in) {
    DlsSirenRt& rt = g_dlsSirenRt;
    if ((rt.mutePinned || rt.yieldPinned || rt.actAsIfOwed) &&
        rt.veh == in.veh) {
        const bool sirenOn = g_p2n.sirenState &&
                             VEHICLE::IS_VEHICLE_SIREN_ON(in.veh);
        const bool declared = in.cfg && in.cfg->hasDecl;
        const DlsSirenPlan plan =
            DlsSirenStep(-1, -1, rt.mutePinned, rt.yieldPinned,
                         g_dlsMutedLatent, sirenOn,
                         g_p2n.muteSirens, g_p2n.actAsIfSiren,
                         declared, rt.actAsIfOwed);
        if (plan.setMuted && g_p2n.muteSirens)
            VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(
                in.veh, plan.mutedValue);
        if (plan.setActAsIf && g_p2n.actAsIfSiren) {
            VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(
                in.veh, plan.actAsIfValue);
            rt.actAsIf = plan.actAsIfValue;
        }
        rt.actAsIfOwed = plan.actAsIfOwed;
        StrBuf line;
        line.Add("siren rt: pins released (DLS off)");
        DlsRtLogPush(line.buf);
    }
    // The pin records die with the regime either way (pins
    // bound to some other car are dropped exactly as
    // DlsSirenTick drops them on a vehicle change).
    rt.mutePinned = false;
    rt.yieldPinned = false;
    rt.yieldOff = false;
    rt.actAsIfOwed = false;
    rt.stage = -1;
    rt.stateStage = -1;
    rt.stateLines = 0;
    rt.logSig = 0xFFFFFFFFu;  // a later On episode re-logs fresh
    DlsPinStandDown();
    DlsForceStandDownAll();
    if (in.indState != 0xFF && g_p2n.setInd) {
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, true,
                                              false);
        VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(in.veh, false,
                                              false);
        in.indState = 0xFF;
    }
}

// Either placement session active (StopPlace's g_place.active,
// TM's g_tm.placing) — the DLS / headlight classifiers'
// stand-down term (AUDIT-I F2, 2026-10-20). Forward-declared
// here in the CompShellOpen() style: both placement globals
// live far below this section, so the predicate is defined
// under the TM globals, where both are visible.
bool PlacementActive();

// ----- D-pad Down game-action block (2026-11-09) -------------------
// StarkillerVv's order: "When in an emergency vehicle, holding
// dpad down should block any game action (switch character and
// record)." D-pad Down is plugin-owned in this context — its
// HOLD is the mute toggle and its TAP steps the ELS tone
// (the classifier below) — but until now the same physical
// press also reached the game, which reads a Down hold as the
// character-switch wheel and surfaces the recording controls.
// The block is the menu capture's shape applied to the driving
// context (HeadlightTick's id-74 ownership is the sibling):
// every frame the player is DRIVING an emergency vehicle
// (the fleet-table test at the call site in DlsTick),
// the physical press's ids are disabled in groups 0+2, and
// the plugin's own classifier keeps seeing the press through
// CtrlDown, whose group-2 read ORs IS_DISABLED_CONTROL_PRESSED
// (menu.cpp) — the disable cannot starve it, exactly as the
// menu's navigation survives MenuCaptureInput. Disabling is
// per-frame: the first frame he is no longer driving an
// emergency vehicle (on foot, a passenger, a civilian car),
// nothing calls this and D-pad Down is exactly stock — no
// residue.
// The id set, each entry evidenced, no blanket extras:
// - kCtrlDown (187, INPUT_FRONTEND_DOWN): the frontend surface
//   of the press and the id the Down classifier itself reads
//   (dev_ng commands_pad.sch count, core.h anchors).
// - kCtrlCharacterWheel (19, INPUT_CHARACTER_WHEEL): the
//   character switch. It is a DIFFERENT control from the
//   classifier's 187 — the same physical press surfaces in
//   group 0 under this action id (core.h's alias resolution:
//   "(D-pad Down, hold)"; the menu capture carries it as the
//   Down alias for the same reason). Disabling 187 alone
//   would leave the wheel live.
// - kCtrlMultiplayerInfo (20, INPUT_MULTIPLAYER_INFO): the
//   remaining group-0 alias of the same physical press (menu
//   capture set membership, same floor logic: an alias left
//   enabled still reaches the game).
// - The recording family rides via CaptureReplayControls
//   (170 / 288 / 289 / the 296-328 block / 349, groups 0+2) —
//   the tree's own capture, called by the menu, both
//   placements and the welcome gate for exactly this leak:
//   on this pad the secondary start/stop (289) reads held
//   while D-pad Down is held (his photo, 2026-10-19; core.h's
//   recording-family note), and the original build's capture
//   disabled 288 / 289 / 302 against the same surface. Every
//   remaining family id is an editor-only control and
//   disabling an unbound id is a no-op (core.h).
// The phone-context aliases (173 cellphone-down, 181 scroll
// back) are NOT in the set: they surface only inside the
// phone UI, which is not this context (and the phone is
// deactivated on duty besides) — the menu capture carries
// them because menus navigate alongside the phone state.
// The block is NOT gated on the DLS master setting, the
// siren state, or — since 2026-11-10 — the DLS instance
// binding. The first build called it below the instance
// gate (`if (!in.veh || !in.cfg) return;` + `cur == in.veh`),
// but the instance binds ONLY for models with a config —
// an embedded default or an SD dls-<model>.xml (DlsResolve)
// — so in the config-less emergency models the block could
// never run at all: ambulance and firetruk carry no config
// BY DESIGN (Phase 4 prep), and neither do pbus, riot2,
// police5, policeb2, polmav or the pol* models in the fleet
// name table; a stale instance bound to a previous car
// closed it in any other car too. His 2026-11-10 photo —
// driver's seat of an emergency vehicle, recording prompts
// live over the minimap — is that gap. The call site now
// computes its own context from the current vehicle (driver
// + VehicleModelKey names the model — the table is the
// tree's emergency-fleet definition) BEFORE the instance
// gate, so the block covers every emergency vehicle the
// mod recognises, config or not. It is also not gated on
// the menu/placement/comp terms the classifier carries:
// where those are up, their own captures already disable a
// superset of this set, so the calls below are the same
// per-frame latches landing twice — harmless — while the
// gate here stays exactly the ordered context: driving an
// emergency vehicle, nothing wider, nothing longer.
void DlsDownBlockInput() {
    static constexpr int32_t kIds[] = {
        kCtrlDown,           // 187 INPUT_FRONTEND_DOWN
        kCtrlCharacterWheel, //  19 INPUT_CHARACTER_WHEEL
        kCtrlMultiplayerInfo, //  20 INPUT_MULTIPLAYER_INFO
    };
    for (int32_t id : kIds) {
        PAD::DISABLE_CONTROL_ACTION(0, id, true);
        PAD::DISABLE_CONTROL_ACTION(2, id, true);
    }
    CaptureReplayControls();
}

// The recording feed pair's suppression — the game's own
// switch (2026-11-10). The pair ("Start Recording" /
// "Turn On Action Replay") is posted by the SP selector
// script, whose display gate reads INPUT_CHARACTER_WHEEL's
// DISABLED state by design — the input block above can
// never suppress it (DPAD-DOWN-BLOCK-2-REPORT's correction
// section convicts the mechanism). What the game itself
// offers instead is the script PROC
// DISABLE_REPLAY_RECORDING_UI_THIS_FRAME(), which sets the
// script global g_sSelectorUI.bReplayFeedDisabledThisFrame
// for exactly one frame; the selector checks the flag
// first and clears it itself on any frame it is not set.
// The field's script-global index is 23145
// (docs/LOADED-SELECTOR-FINDINGS.md, 2026-11-14): the
// selector the game actually loads is the RELEASE
// (-final) compile in update2.rpf's script_rel.rpf —
// g_sSelectorUI base 23011 + field offset 134,
// re-derived from that binary (gate load at code 11436,
// per-frame clear store at code 1852, the flag's only
// store). The earlier figure, 23412 (base 23192 + field
// 220, SELECTOR-GLOBAL-INDEX-2026-11-10.md), was derived
// from the DEBUG compile in script.rpf, which the game
// never loads; in the release layout 23412 is struct
// offset 401, a cell the gate never reads — the hardware
// probe (68a91241) proved that cell sat pinned at 1
// while the pair still posted. The DO_CONTROLLER call
// order stands as re-verified 2026-11-14: the UI check
// runs BEFORE the flag's copy-and-clear inside the same
// selector pass, so a per-frame write from any
// cooperative peer is always observed at the next pass.
//
// SCOPE (StarkillerVv, 2026-11-14, final): "Just remove it
// from the game when mod is loaded" — the pair must NEVER
// appear while LSPDNX is loaded, so this write is ALWAYS
// ON. As shipped (32d63cf0) the write rode the block's own
// context (the old call site in DlsTick): every frame he
// drove an emergency vehicle. His verdict on that leg,
// 2026-11-14: the pair STILL shows in the car, and on foot
// too. The call now lives on Run()'s main tick path
// (core.cpp),
// gated only on a live player — car, on foot, menus open,
// any DLS mode incl. stage=-1 auto — and the selector's
// own clear still leaves no residue on the frames the mod
// is not running. Safety: the host pointer is re-fetched
// and null-checked EVERY frame before any write; a null
// return retires suppression for the session, logged
// once. The two one-time lines now go to the stations
// event ring (StopLogCp), NOT the DLS runtime ring: the
// ring's 1 Hz "siren state:" pushes evicted the 32d63cf0
// line before any upload, part of why the failure stayed
// invisible. The armed line carries the value seen before
// our first write AND the value read back after it, so
// the next boot's log settles whether the write lands.
//
// CORRECTION (2026-11-14, later): the always-on build
// (f43b0edd) still posted the pair. The probe and the
// loaded-selector pass convicted the INDEX, not the
// context: the write was landing in a cell the running
// selector never reads. With 23145 the write targets
// the cell the release selector's gate actually reads.
constexpr int32_t kSelectorReplayFeedGlobal = 23145;
bool g_replaySuppressLogged = false;
bool g_replaySuppressDead = false;
void ReplayPromptSuppress() {
    if (g_replaySuppressDead) return;
    uint64_t* p = getGlobalPtr(kSelectorReplayFeedGlobal);
    if (!p) {
        StopLogCp("replay prompts: getGlobalPtr(23145) null"
                  " - suppression off for the session");
        g_replaySuppressDead = true;
        return;
    }
    if (!g_replaySuppressLogged) {
        g_replaySuppressLogged = true;
        const int32_t pre = int32_t(*p);
        *p = 1;
        StrBuf line;
        line.Add("replay prompts: suppression armed pre=");
        line.Num(pre);
        line.Add(" post=");
        line.Num(int32_t(*p));
        StopLogCp(line.buf);
        return;
    }
    *p = 1;
}

// Whether another UI owns the pad this frame, for the
// classifier suspension in DlsTick (2026-11-10, his order:
// no menu — LSPDNX's or MG's — may move the car systems).
// LSPDNX's own menu and the computer shell carry real open
// state in-tree and name themselves. The MG (ragemenu)
// menu has no such state readable here; its standing tell
// is the pad-disable side effect — while it is open it
// disables D-pad Up (188) in groups 0 and 2 every frame,
// and IS_CONTROL_ENABLED reports that. The precedent is
// the CompuTeLink opener's mgOwnsPad gate
// (records_computelink.cpp, the 2026-10-19 mgprobe
// verdict): LSPDNX's own disables of 188 come only from
// MenuCaptureInput, which runs in own-UI states (own menu,
// selector scene, placements, the computer shell) — every
// one of them a pad-owning state in which the classifiers
// should stand down anyway, so the union below is exact
// for this use.
bool DlsMenuOwnsPad() {
    if (g_menu.open || CompShellOpen()) return true;
    return !PAD::IS_CONTROL_ENABLED(0, kCtrlUp) ||
           !PAD::IS_CONTROL_ENABLED(2, kCtrlUp);
}

void DlsTick() {
    ProbePhase2Natives();
    DlsInstance& in = g_dls;
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    Vehicle cur = 0;
    bool driving = false;
    if (ready && g_p2n.vehIn) {
        cur = PED::GET_VEHICLE_PED_IS_IN(ped, false);
        if (cur) {
            driving = g_p2n.seatPed &&
                      VEHICLE::GET_PED_IN_VEHICLE_SEAT(cur, -1, false) == ped;
        }
    }
    // D-pad Down game-action block (2026-11-09; context
    // widened 2026-11-10 — see DlsDownBlockInput above):
    // while he is DRIVING an emergency vehicle, the game
    // never sees D-pad Down — no character wheel — while
    // the plugin's own Down reads keep working through the
    // disabled-aware path. The context is computed HERE, from
    // the current vehicle alone, before the instance gate
    // below: the instance binds only for config models, so an
    // instance-gated block can never run in the config-less
    // emergency models (ambulance / firetruk by design, and
    // the rest of the fleet name table without embedded
    // defaults). VehicleModelKey is the tree's own
    // emergency-fleet test (it names the emergency fleet only;
    // nullptr = not an emergency vehicle). Per-frame like
    // every capture: the first frame he is not the driver of
    // an emergency vehicle, nothing calls it — no residue.
    // (The recording prompt pair is NOT this block's business
    // any more: its suppression is always-on from Run()'s
    // main tick since 2026-11-14 — see ReplayPromptSuppress
    // above. The 32d63cf0 call that rode this context was
    // removed with it; this block's input behaviour is
    // byte-stable.)
    if (driving && cur &&
        VehicleModelKey(uint32_t(ENTITY::GET_ENTITY_MODEL(cur)))) {
        DlsDownBlockInput();
    }
    if (in.veh && !ENTITY::DOES_ENTITY_EXIST(in.veh)) {
        DlsPinStandDown();
        g_dlsSirenRt.mutePinned = false;  // its car is gone
        g_dlsSirenRt.yieldPinned = false;
        g_dlsSirenRt.yieldOff = false;
        DlsToneForget();  // its car is gone (the tone state
                          // is forgotten; a re-pointed FAST
                          // slot is restored first — the set
                          // is shared game data, not the car)
        DlsForceClearAll();
        DlsMemReleaseAll(); // the written block outlives the car
        const int32_t resetStage = DlsInitialStage(in.cfg);
        in.veh = 0;
        in.cfg = nullptr;
        in.model = 0;
        in.source = 0;
        in.sel = 0;
        in.stage = resetStage; // reset to the attach state
        in.settingId = 0;
        in.indState = 0xFF;
        // A D-pad press in progress dies with its vehicle —
        // the one press the tap/hold contract drops (nothing left
        // to act on); clearing here also keeps a stale press from
        // classifying against the next instance.
        g_dleftDown = false;
        g_dleftConsumed = false;
        g_ddownDown = false;
        g_ddownConsumed = false;
    }
    if (cur && cur != in.veh) {
        const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(cur));
        int32_t src = 0, sel = 0;
        const DlsCfg* cfg = DlsResolve(model, src, sel);
        if (cfg) {
            if (in.veh) DlsShutdownInstance(in);
            DlsAttach(in, cur, cfg, src, model, sel);
        }
        // A vehicle without a DLS config doesn't detach the instance:
        // the lit vehicle keeps its pattern running where it was left,
        // and re-entering it resumes control.
    }
    if (!in.veh || !in.cfg) return;
    // (The D-pad Down game-action block runs earlier in this
    // tick, above this instance gate — see the call after
    // the driving computation. It still precedes the Down
    // classifier below, the HeadlightTick order: disable
    // first, then sample through the disable.)
    // The DLS master switch (2026-11-01): one predicate read
    // per tick steers the whole runtime below. The falling
    // edge runs the one-time entry teardown (latch release +
    // pin/indicator stand-down in DlsOffEnterInstance; the
    // table restore itself is the sync's, called inactive
    // below). While off, the classifier further down still
    // runs — its hold half switches the stock siren off
    // (DlsOffModeSirenOff) — but its tap (the stage cycle) is
    // gated inside DlsDleftCycleTap, and every write path
    // under the sync stands down.
    const bool dlsOn = DlsEnabled();
    if (dlsOn != g_dlsEnabledPrev) {
        g_dlsEnabledPrev = dlsOn;
        if (!dlsOn) DlsOffEnterInstance(in);
    }
    // Duty start lands a declared-config car OFF (Phase 4: a
    // car starts OFF at boot, on vehicle entry, and at duty
    // start): the off->on duty edge drops the instance to the
    // OFF state; the sync below restores the snapshot once.
    // Legacy-config cars keep their standing stage.
    if (g_core.onDuty != g_dlsDutyPrev) {
        const bool wasDuty = g_dlsDutyPrev;
        g_dlsDutyPrev = g_core.onDuty;
        if (!wasDuty && g_core.onDuty && in.cfg && in.cfg->hasDecl) {
            in.stage = kDlsStageOff;
        }
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    // The D-pad classifiers (driver only, menu closed).
    // Phase 4 scheme (2026-11-07, his order): D-pad Left TAP =
    // siren ON + advance the stage (from OFF it enters Stage 1;
    // at the last declared stage it wraps to Stage 1); D-pad
    // Left HOLD = siren OFF (the per-car OFF state).
    // D-pad Down HOLD = the mute/unmute toggle (it moved off
    // Left); D-pad Down TAP = the ELS-way tone step
    // (2026-11-09: Wail -> Yelp -> Priority -> Wail, driven
    // through the game's own siren machine by DlsToneTick —
    // a tap in a context where the tone feature cannot act
    // is inert there, never an error). While the DLS master
    // setting is Off, the Left classifier instead: tap inert,
    // HOLD = the stock siren switches off (2026-11-08,
    // DlsOffModeSirenOff; before that, the 2026-11-01 legacy
    // mute toggle) — and the Down classifier stands down
    // entirely, so Off mode carries no mute toggle.
    // Classification is by measured press duration (rising-edge
    // sample to release sample), the standing contract: shorter
    // than kDleftHoldMs = tap (fires on release — a tap is only
    // known to be a tap once it has ended); at/past it = hold
    // (fires at the threshold crossing while still held, or at
    // the release if the crossing fell between samples — the
    // same press can never classify two ways). EVERY press
    // produces exactly one action, exactly once. The mute
    // toggle flips the STORED latent (g_dlsMutedLatent) at the
    // moment the hold fires — no state is captured at the
    // press edge and nothing is read live (2026-11-08
    // reliability fix): the flip is a pure function of the
    // player's own switch, because any live audio read can
    // land inside the game's random siren-audio engagement
    // delay and invert the outcome. Context lost mid-press
    // (the gate below drops:
    // menu opens, the player leaves or the instance rebinds) is
    // NOT a silent discard: the press is classified at the drop
    // by its duration-so-far and fires its one action against
    // the bound instance. The single exception is the vehicle
    // ceasing to exist mid-press (the detach above clears the
    // state) — there is nothing left to act on. A second
    // exception class landed 2026-11-10 (his menu orders): a
    // drop — or a whole press — under a menu's pad ownership
    // or an LB hold is swallowed, never classified, and a
    // press spanning the suspension's end stays dead until
    // its release (the branches below).
    // Placement terms (AUDIT-I F2, 2026-10-20): both placement
    // sessions (StopPlace's g_place.active, TM's g_tm.placing)
    // are reachable seated — the normal case — and their
    // editors claim the pad, so the classifiers stand down for
    // the whole session. The terms live in
    // the gate (and in the drop guard below, the welcome gate's
    // own shape) because the sampling is disabled-aware
    // (CtrlDown ORs IS_DISABLED_CONTROL_PRESSED): suppressing
    // 189 in the placement captures could never stand this
    // classifier down. The captures suppress 189/190/74 as well,
    // for the game's sake (see StopPlaceCapture).
    if (!(driving && cur == in.veh && !g_menu.open &&
          !CompShellOpen() && !g_welcomeGate &&
          !PlacementActive())) {
        // Welcome-gate drop: a press in flight when the screen
        // arms is cleared WITHOUT classifying — it dies with the
        // screen, the vehicle-gone exception's class (there is
        // nothing legitimate left to act on: the screen owned
        // the press). While the gate holds, the sampling branch
        // below is unreachable, so no press that touches the
        // screen's lifetime ever enters this classifier. A
        // placement session opening carries the same silent
        // class (its guard terms below): the editor owns the
        // press, so it is cleared, never classified.
        if (!g_welcomeGate && !PlacementActive()) {
            // Menu/LB drop (2026-11-10): a drop whose cause
            // is a menu taking the pad — LSPDNX's own opening
            // mid-press, the computer shell, the MG menu's
            // disable landing — or LB coming down mid-press
            // does NOT classify: the press is swallowed whole
            // (his order: menus and the LB chords never move
            // the car systems), and any direction still
            // physically down is latched dead until its
            // release, so the press cannot re-register when
            // the gate reopens. Every other drop keeps the
            // standing classify-at-the-drop contract below.
            const bool menuDrop =
                DlsMenuOwnsPad() || CtrlDown(kCtrlLb);
            if (menuDrop) {
                if (CtrlDown(kCtrlLeft)) g_dleftSwallow = true;
                if (CtrlDown(kCtrlDown)) g_ddownSwallow = true;
            }
            if (!menuDrop && g_dleftDown && !g_dleftConsumed) {
                if (now - g_dleftPressAt >= kDleftHoldMs) {
                    if (dlsOn)
                        DlsDleftHoldOff(in);
                    else
                        DlsOffModeSirenOff(in.veh);
                } else {
                    DlsDleftCycleTap(in);
                }
            }
            if (!menuDrop && g_ddownDown && !g_ddownConsumed &&
                dlsOn) {
                if (now - g_ddownPressAt >= kDleftHoldMs)
                    DlsDleftFireHold(in.veh);
                else
                    DlsToneTap(now); // classified at the drop
                                     // as a tap: the tone step
            }
        }
        g_dleftDown = false;
        g_dleftConsumed = false;
        g_ddownDown = false;
        g_ddownConsumed = false;
    } else if (DlsMenuOwnsPad() || CtrlDown(kCtrlLb)) {
        // Suspended (2026-11-10, his orders): a menu owns
        // the pad — LSPDNX's own states reach here only via
        // the MG-disable tell (the gate above already stands
        // this branch down for g_menu.open / the shell; the
        // tell covers the MG menu and any own capture state)
        // — or LB is held, the bumper half of the opener
        // chords (LB + Left the Pullover menu's, LB + Down
        // the MG menu's). Both classifiers stand down: an
        // in-flight press is swallowed whole — cleared
        // here, never classified — and any direction still
        // physically down is latched dead until its
        // release, so a press spanning the suspension (held
        // through a menu's close, or through LB coming up)
        // cannot fire on the far side. Burst timers, the
        // surface driver, the Down input block and the
        // prompt suppression are not input; they keep
        // running below exactly as before.
        if (CtrlDown(kCtrlLeft)) g_dleftSwallow = true;
        if (CtrlDown(kCtrlDown)) g_ddownSwallow = true;
        g_dleftDown = false;
        g_dleftConsumed = false;
        g_ddownDown = false;
        g_ddownConsumed = false;
    } else {
        // A direction still held from a suspension stays
        // dead until it is seen up (the swallow latch) —
        // the spanning press never registers as a fresh
        // rising edge. (The pre-2026-11-10 LB mask on Left
        // is subsumed by the suspension above, which also
        // covers LB arriving mid-press, where the mask used
        // to collapse the sample into a firing release.)
        bool down = CtrlDown(kCtrlLeft);
        if (!down)
            g_dleftSwallow = false;
        else if (g_dleftSwallow)
            down = false;
        if (down && !g_dleftDown) {
            g_dleftDown = true;
            g_dleftConsumed = false;
            g_dleftPressAt = now;
        } else if (down && !g_dleftConsumed &&
                   now - g_dleftPressAt >= kDleftHoldMs) {
            g_dleftConsumed = true; // the hold fires once, here
            if (dlsOn)
                DlsDleftHoldOff(in);
            else
                DlsOffModeSirenOff(cur);
        } else if (!down && g_dleftDown) {
            g_dleftDown = false;
            if (!g_dleftConsumed) {
                if (now - g_dleftPressAt >= kDleftHoldMs) {
                    // crossed between samples
                    if (dlsOn)
                        DlsDleftHoldOff(in);
                    else
                        DlsOffModeSirenOff(cur);
                } else {
                    DlsDleftCycleTap(in);
                }
            }
        }
        // D-pad Down: the mute toggle's home is the HOLD
        // (DLS On only); the TAP steps the ELS-way tone
        // selection (2026-11-09). LB + Down is the MG
        // menu's opener chord — the suspension above owns
        // every LB-held press, so no mask is needed here.
        bool ddown = CtrlDown(kCtrlDown);
        if (!ddown)
            g_ddownSwallow = false;
        else if (g_ddownSwallow)
            ddown = false;
        if (ddown && !g_ddownDown) {
            g_ddownDown = true;
            g_ddownConsumed = false;
            g_ddownPressAt = now;
        } else if (ddown && !g_ddownConsumed &&
                   now - g_ddownPressAt >= kDleftHoldMs) {
            g_ddownConsumed = true; // the hold fires once, here
            if (dlsOn) DlsDleftFireHold(cur);
        } else if (!ddown && g_ddownDown) {
            g_ddownDown = false;
            if (!g_ddownConsumed) {
                if (now - g_ddownPressAt >= kDleftHoldMs) {
                    if (dlsOn)
                        DlsDleftFireHold(cur); // crossed between
                                               // samples
                } else if (dlsOn) {
                    DlsToneTap(now); // the tap fires the tone
                                     // step (inert where the
                                     // tone feature cannot act)
                }
            }
        }
    }
    // The stage's siren pattern lives in the settings table now:
    // reconcile the memory backend with the instance's desire (this
    // is where a stage change becomes table writes, and where
    // the no-stage sentinel / detach becomes a restore), then step
    // the special
    // lights that have no table slots. DLS Off passes the
    // desire as inactive: the sync restores any written block
    // exactly once (the Stage 3 path) and then holds nothing —
    // no compose, BPM or head/tail writes from this runtime
    // while the setting is off.
    if (!g_sceneSirenOwnsSync)
        DlsMemSync(dlsOn, in.cfg, in.stage, in.settingId, in.veh);
    // The v23 runtimes (after the sync, so both key off the
    // stage the backend just applied): the siren runtime
    // (§2, corrected — an Off stage mutes + sets has_siren_on
    // off and latches, the siren system itself untouched;
    // Auto stages are the manual toggle's alone) and the
    // buffer pin (engages on the applied stage's master +
    // pin slot, with its normal BeatNumber gate on every
    // stage — the siren stays engaged under the Off latch).
    // While the scene audition owns the sync, both stand
    // down with it. DLS Off stands them down the same way:
    // no siren-owner writes, no pin writes, and no indicator
    // stepping (DlsRunInstance) reach the car while off.
    if (!g_sceneSirenOwnsSync && dlsOn) {
        DlsSirenTick(in, driving && cur == in.veh, now,
                     g_dlsMutedLatent);
        // The ELS-way tone driver rides the same block (after
        // the siren runtime, so the frame's mute write is
        // already placed): it holds the game's own siren
        // machine on the selected tone while the siren sounds.
        DlsToneTick(in, driving && cur == in.veh, now);
        DlsPinTick(in, driving && cur == in.veh);
        // The breathe forcer runs on the bound instance even
        // on foot — its on-foot hold is the point (the pin, by
        // contrast, is a driving-only driver). It stands down
        // with everything else in the else branch.
        DlsForceTick(in, driving && cur == in.veh);
    } else {
        DlsPinStandDown();
        DlsToneStandDown();
        DlsForceStandDownAll();
    }
    if (dlsOn) DlsRunInstance(in, now);
}

// ----- headlight control (D-pad Right) -----------------------------------------
// StarkillerVv's replacement for the vanilla headlight cycle
// (2026-10-18, built after the menu round 2 in the same build):
// while the player is DRIVING with the menu closed, D-pad Right is
// plugin-owned — one TAP toggles the headlights on/off, a HOLD
// flips high beam / low beam — and the vanilla off -> low -> high
// cycle never sees the press: id 74 (INPUT_VEH_HEADLIGHT) is
// disabled in groups 0+2 on every gated frame and read through
// a dedicated group-0 disabled-aware sample (see the sample
// site: id 74 is a PLAYER_CONTROL action, and the generic
// CtrlDown helper's group-2 routing never saw it — the
// 2026-10-19 latch), so a press can never double-act. While
// the menu is open the handler is inert (the
// menu owns the D-pad) and id 74 sits in the menu capture set
// instead, so an open menu cannot toggle headlights behind
// itself; on foot the handler is inert and nothing is touched
// (DoorLock's on-foot right-D-pad use reads a different id).
//
// Gestures mirror the D-pad Left tap/hold discipline exactly:
// classification by measured press duration at the same 600 ms
// threshold, exactly one action per press, no dead presses. A tap
// fires its power toggle on RELEASE; a hold fires its beam flip
// ONCE at the threshold crossing while still held (visible
// feedback under the finger), and the release after a hold does
// nothing. A press whose context drops mid-press is classified
// at the drop by its duration-so-far and fires its one action —
// with one exception, the same class as the D-pad Left scheme's
// vehicle-gone drop: when the press's target is gone (the bound
// vehicle ceased to exist, or the player is no longer seated in
// it) the press dies with its context and nothing acts on a car
// he has left. A menu opening over the car he is still driving
// is NOT that exception — the press classifies at the drop.
//
// State: GET_VEHICLE_LIGHTS_STATE (probed as lightsState since
// Phase 2, first called here) is read at binding to SEED the
// tracked state and at every fire as log evidence — but since
// the 2026-10-20 latch verdict it is NOT the branch authority
// inside a binding: the tracked state is (HeadlightBranchState
// carries the conviction). Writes:
// SET_VEHICLE_LIGHTS with the FORCE pair — dev_ng's
// VEHICLE_LIGHT_SETTING enum (commands_vehicle.sch): 1 =
// FORCE_VEHICLE_LIGHTS_OFF, 2 = FORCE_VEHICLE_LIGHTS_ON; the pair
// Rockstar's own freemode scripts ship with (GB_GANGOPS_VEHICLES,
// fm_content_vip_contract_1_ballas) because a player toggle must
// HOLD its state, while the SET pair (3/4) is momentary and hands
// control straight back to the game's light logic — and
// SET_VEHICLE_FULLBEAM (dev_ng: (VEHICLE_INDEX, BOOL)) for the
// beam. The selected beam is remembered per bound vehicle
// (session-level, one slot, the DLS instance's binding
// discipline): binding to a car reads its live beam as the
// starting memory, turning the lights ON applies the remembered
// beam, and a hold while the lights are OFF flips the memory
// only — nothing visible, by spec. No feed lines: the state is
// directly visible.
//
// This is a PLAYER control, not a config: it does not engage the
// headlight-independence rule (which binds DLS configs and the
// engine's settings-table writes — the never-write-white-lamps
// color rule in DlsMemApplyMode), and it never
// interacts with the traffic-stop machinery or
// the D-pad Left stage/mute scheme: disjoint control id, disjoint
// state, and its gate (driving, menu closed) keeps it out of
// every menu-open state outright. Fail-safe: the handler arms
// only when all three natives are registered (lightsState /
// setLights / setFullbeam probed); otherwise it never suppresses
// and vanilla keeps the control.
constexpr int32_t kHeadlightHoldMs = 600; // the D-pad Left threshold
constexpr int32_t kLightsForceOn = 2;     // VEHICLE_LIGHT_SETTING
struct HeadlightCtl {
    Vehicle veh = 0;       // bound vehicle (0 = none)
    bool beamHigh = false; // remembered beam for veh
    bool down = false;
    bool consumed = false;
    int32_t pressAt = 0;
    // Tracked on/off state for veh: seeded from the live read
    // at binding, updated by every fire's own write. It is the
    // branch authority inside a binding (HeadlightBranchState
    // carries the 2026-10-20 conviction): the live read only
    // seeds it and testifies in the log. A fire on a vehicle
    // with no tracked state (the seed read failed at binding)
    // falls back to the fire's own live read, and a fire with
    // neither dies logged as src=none.
    bool trkValid = false;
    bool trkOn = false;
};
HeadlightCtl g_hl;
bool HeadlightReadState(Vehicle veh, bool& onOut, bool& beamOut) {
    // The state lives in the two INT out-params (dev_ng:
    // GET_VEHICLE_LIGHTS_STATE(VEHICLE_INDEX, INT&, INT&)). What
    // the FUNC BOOL return MEANS is not documented — success
    // flag or a state echo — and the old read treated a false
    // return as call failure, which under a state-echo return
    // silently kills exactly one direction of the toggle (the
    // 2026-10-19 headlight audit; PHASE2-DLS-MEMORY.md). The
    // outs are the documented carriers, so read them directly:
    // -1 sentinels prove the native actually wrote them, and
    // the return value is deliberately ignored.
    int32_t on = -1, beam = -1;
    (void)VEHICLE::GET_VEHICLE_LIGHTS_STATE(veh, &on, &beam);
    if (on < 0 || beam < 0) return false; // outs untouched: no state
    onOut = on != 0;
    beamOut = beam != 0;
    return true;
}
// The fire path's read: the same sentinel discipline as
// HeadlightReadState, but it keeps the raw outs — a -1 in the
// fire log is the untouched sentinel itself, the port-truth
// evidence the latch investigation asked for (§7).
struct HlFireState {
    bool valid = false;
    int32_t onRaw = -1, beamRaw = -1;
    bool on = false, beam = false;
};
HlFireState HeadlightReadFire(Vehicle veh) {
    HlFireState s;
    (void)VEHICLE::GET_VEHICLE_LIGHTS_STATE(veh, &s.onRaw,
                                            &s.beamRaw);
    if (s.onRaw >= 0 && s.beamRaw >= 0) {
        s.valid = true;
        s.on = s.onRaw != 0;
        s.beam = s.beamRaw != 0;
    }
    return s;
}
// One stations.txt line per fire (HlLogPush, with the station
// log): kind, game time, vehicle, the hold's memory flip
// (mem=, holds only), the pre-write read (raw outs + ok=),
// the state the branch ran on (src=read / tracked / none),
// the write issued (OFF / ON / BEAM / NONE), and the raw outs
// read back after the write (post=). Fires only — nothing
// here runs per frame.
void HeadlightLogFire(const char* kind, int32_t now, Vehicle veh,
                      int32_t memBefore, const HlFireState& pre,
                      const char* src, const char* write,
                      const HlFireState& post) {
    char line[kHlLogLineCap];
    int len = 0;
    const int cap = kHlLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "hl ");
    LogCat(line, len, cap, kind);
    LogCat(line, len, cap, " t=");
    LogNum(line, len, cap, now);
    LogCat(line, len, cap, " veh=");
    LogNum(line, len, cap, int32_t(veh));
    if (memBefore >= 0) {
        LogCat(line, len, cap, " mem=");
        LogNum(line, len, cap, memBefore);
        LogCat(line, len, cap, "->");
        LogNum(line, len, cap, memBefore ? 0 : 1);
    }
    LogCat(line, len, cap, " pre=");
    LogNum(line, len, cap, pre.onRaw);
    LogCat(line, len, cap, ",");
    LogNum(line, len, cap, pre.beamRaw);
    LogCat(line, len, cap, " ok=");
    LogNum(line, len, cap, pre.valid ? 1 : 0);
    LogCat(line, len, cap, " src=");
    LogCat(line, len, cap, src);
    LogCat(line, len, cap, " write=");
    LogCat(line, len, cap, write);
    LogCat(line, len, cap, " post=");
    LogNum(line, len, cap, post.onRaw);
    LogCat(line, len, cap, ",");
    LogNum(line, len, cap, post.beamRaw);
    HlLogPush(line);
}
// The branch state a fire runs on. CONVICTION (hardware,
// 2026-10-20, on the 756b40fe lineage): "Once i lightup my
// headlight, they wont go off anymore, and no highbeam
// either." The press sample was already fixed, the writes are
// dev_ng-verified (FORCE pair + FULLBEAM — §2 of the
// investigation), and the tree-wide stomper census is clean
// (the only SET_VEHICLE_LIGHTS / SET_VEHICLE_FULLBEAM call
// sites in the tree are the two fire functions). His symptom
// is the exact fixed point of branching on the live read:
// the ON write fired (lights lit and held), then every later
// fire branched on pre.on == false — the read's on-out never
// reflected the FORCE_ON write (whether the port's outs are
// swapped, on carrying the beam flag — 0 in low beam — or
// the on-out simply never tracks the forced state, the read
// is sentinel-VALID but not truthful, and a valid read
// outranked the tracked state, so the fallback the tick was
// built with never engaged). The 756b40fe design claim —
// "correct in both worlds" — fell short exactly here: it
// covered the read-DEAD world (src=tracked) but not the
// read-LYING one.
// The repair is an authority swap, not a redesign: inside a
// binding, the tracked state (our own write history — ground
// truth in every read world, and the only writes that can
// land while bound: control 74 is disabled every gate-live
// frame and nothing else in the tree writes these natives)
// decides the branch. The live read still seeds the binding
// and still testifies as the log's pre=/post= evidence; it
// is the branch authority ONLY for a fire with no tracked
// state to run on. src= names the authority used, as before.
bool HeadlightBranchState(Vehicle veh, const HlFireState& pre,
                          const char*& src, bool& onOut) {
    if (veh == g_hl.veh && g_hl.trkValid) {
        src = "tracked";
        onOut = g_hl.trkOn;
        return true;
    }
    if (pre.valid) {
        src = "read";
        onOut = pre.on;
        return true;
    }
    src = "none";
    return false;
}
void HeadlightFireTap(Vehicle veh) {
    const int32_t now = MISC::GET_GAME_TIMER();
    const HlFireState pre = HeadlightReadFire(veh);
    const char* src = "none";
    bool on = false;
    const bool have = HeadlightBranchState(veh, pre, src, on);
    const char* write = "NONE";
    if (have && on) {
        VEHICLE::SET_VEHICLE_LIGHTS(veh, kLightsForceOff);
        write = "OFF";
        if (veh == g_hl.veh) {
            g_hl.trkValid = true;
            g_hl.trkOn = false;
        }
    } else if (have) {
        VEHICLE::SET_VEHICLE_LIGHTS(veh, kLightsForceOn);
        VEHICLE::SET_VEHICLE_FULLBEAM(veh, g_hl.beamHigh);
        write = "ON";
        if (veh == g_hl.veh) {
            g_hl.trkValid = true;
            g_hl.trkOn = true;
        }
    }
    const HlFireState post = HeadlightReadFire(veh);
    HeadlightLogFire("tap", now, veh, -1, pre, src, write, post);
}
void HeadlightFireHold(Vehicle veh) {
    const int32_t now = MISC::GET_GAME_TIMER();
    const int32_t memBefore = g_hl.beamHigh ? 1 : 0;
    g_hl.beamHigh = !g_hl.beamHigh;
    const HlFireState pre = HeadlightReadFire(veh);
    const char* src = "none";
    bool on = false;
    const bool have = HeadlightBranchState(veh, pre, src, on);
    const char* write = "NONE";
    if (have && on) {
        VEHICLE::SET_VEHICLE_FULLBEAM(veh, g_hl.beamHigh);
        write = "BEAM";
        if (veh == g_hl.veh) {
            g_hl.trkValid = true;
            g_hl.trkOn = true;
        }
    }
    // Lights off: the flip lives in the memory only (spec).
    const HlFireState post = HeadlightReadFire(veh);
    HeadlightLogFire("hold", now, veh, memBefore, pre, src,
                     write, post);
}
void HeadlightTick() {
    ProbePhase2Natives();
    if (!g_p2n.lightsState || !g_p2n.setLights || !g_p2n.setFullbeam)
        return; // never arms: no suppression, vanilla keeps id 74
    Ped ped = 0;
    Vehicle cur = 0;
    bool driving = false;
    const bool ready = PlayerReady(ped);
    if (ready && g_p2n.vehIn) {
        cur = PED::GET_VEHICLE_PED_IS_IN(ped, false);
        if (cur) {
            driving = g_p2n.seatPed &&
                      VEHICLE::GET_PED_IN_VEHICLE_SEAT(cur, -1, false) == ped;
        }
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    // G-02 (2026-10-30, his Phase 4 call): while the seated
    // booking confirm is live, D-pad Right is custody's press,
    // not a headlight press. The predicate is custody's
    // read-only exposure of exactly the state its own tick
    // reads the press under; this tick runs earlier in the
    // frame than CustodyTick, and the state it reads was armed
    // by the dropoff context in prior frames, not by the press
    // itself — so the term is already true on the confirm
    // press's own frame. The term joins placement's silent
    // class: in the gate here and in the guard below.
    const bool bookLive = ready && CustodyBookingConfirmLive(ped);
    if (!driving || g_menu.open || CompShellOpen() ||
        g_welcomeGate || PlacementActive() || bookLive) {
        // Context drop. A pending press classifies at the drop and
        // fires its one action when its target is still his — the
        // menu opened over the car he is still seated in (driving
        // still true; only the menu half of the gate dropped). A
        // press whose car is gone or left dies silently. The
        // welcome gate is the silent class too: a press in flight
        // when the screen arms dies with the screen (the sampling
        // below is unreachable while the gate holds, so a press
        // that touches the screen's lifetime never starts here).
        // The placement terms (AUDIT-I F2, 2026-10-20) are the
        // same silent class, in the gate and in the guard below:
        // a placement session owns the pad, so no headlight tap
        // or beam hold fires while either editor is active (the
        // gate term is load-bearing — the sample below is a
        // dedicated disabled-aware read of id 74, so capture-side
        // suppression alone could never stand this handler down;
        // the placement captures suppress 74 too, which also
        // keeps the vanilla cycle from seeing the press once
        // this handler's own every-frame disable stands down).
        // The booking term is the same silent class again: a
        // headlight press in flight when the confirm arms dies
        // with the context, never classifies.
        if (bookLive) {
            // The game-facing half of the G-02 term: with the
            // classifier stood down, its every-frame disable
            // of 74 lapses, and no capture owns the booking
            // context (the placement editors have their own) —
            // so the handler keeps the control disabled itself
            // while the confirm is live, and the vanilla
            // headlight cycle never sees the confirm press
            // either. The booking read is frontend 190, a
            // different id: this disable cannot starve it.
            PAD::DISABLE_CONTROL_ACTION(0, kCtrlVehHeadlight, true);
            PAD::DISABLE_CONTROL_ACTION(2, kCtrlVehHeadlight, true);
        }
        if (!g_welcomeGate && !PlacementActive() && !bookLive &&
            g_hl.down && !g_hl.consumed && g_hl.veh &&
            cur == g_hl.veh && driving &&
            ENTITY::DOES_ENTITY_EXIST(g_hl.veh)) {
            if (now - g_hl.pressAt >= kHeadlightHoldMs)
                HeadlightFireHold(g_hl.veh);
            else
                HeadlightFireTap(g_hl.veh);
        }
        g_hl.down = false;
        g_hl.consumed = false;
        if (!cur || !ENTITY::DOES_ENTITY_EXIST(cur)) g_hl.veh = 0;
        return;
    }
    // Gate live: own the control, bind to the car.
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlVehHeadlight, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlVehHeadlight, true);
    if (cur != g_hl.veh) {
        g_hl.veh = cur;
        g_hl.down = false;
        g_hl.consumed = false;
        g_hl.beamHigh = false;
        g_hl.trkValid = false;
        g_hl.trkOn = false;
        bool on = false, beam = false;
        if (HeadlightReadState(cur, on, beam)) {
            g_hl.beamHigh = beam;
            g_hl.trkValid = true;
            g_hl.trkOn = on;
        }
    }
    // LB held makes D-pad Right the Backup opener (BACKUP.md):
    // the headlight press stands down while LB is down, so the
    // combo never blinks the lights on its way into the radio.
    // The sample itself is a dedicated group-0 disabled-aware
    // read (the StopHornDown shape): id 74 is a PLAYER_CONTROL
    // vehicle action, and the generic CtrlDown helper reads
    // group 2 only — its group-0 fallthrough is scoped to
    // 189/190 — so CtrlDown(74) never saw a press, the
    // classifier never ran, and the every-frame disable above
    // froze the lamps in whatever state they held (the
    // 2026-10-19 latch; docs/HEADLIGHT-STANIER-INVESTIGATION
    // .md). CtrlDown itself is NOT widened: its group-2-first
    // semantics are load-bearing for the frontend actions.
    const bool down =
        (PAD::IS_CONTROL_PRESSED(0, kCtrlVehHeadlight) ||
         PAD::IS_DISABLED_CONTROL_PRESSED(0, kCtrlVehHeadlight)) &&
        !CtrlDown(kCtrlLb);
    if (down && !g_hl.down) {
        g_hl.down = true;
        g_hl.consumed = false;
        g_hl.pressAt = now;
    } else if (down && !g_hl.consumed &&
               now - g_hl.pressAt >= kHeadlightHoldMs) {
        g_hl.consumed = true; // the hold fires once, here
        HeadlightFireHold(cur);
    } else if (!down && g_hl.down) {
        g_hl.down = false;
        if (!g_hl.consumed) {
            if (now - g_hl.pressAt >= kHeadlightHoldMs)
                HeadlightFireHold(cur); // crossed between samples
            else
                HeadlightFireTap(cur);
        }
    }
}

// ----- DLS menu page (Duty menu, page 1) -----------------------------------------
constexpr int32_t kDlsMenuRows = 3;
int32_t DlsMenuRowCount() { return kDlsMenuRows; }
// Display name of a config source (the footer's config name).
// Phase 4: the tiers are gone — a config is the car's embedded
// default or its per-car SD override file.
void DlsSelName(int32_t sel, StrBuf& out) {
    if (sel == 1) out.Add("Embedded");
    else if (sel == 2) out.Add("SD file");
    else out.Add("none");
}
void DlsMenuRow(int32_t row, const char*& label, StrBuf& value) {
    DlsInstance& in = g_dls;
    switch (row) {
        case 0:
            label = "Stage";
            if (!in.cfg) value.Add("-");
            else if (!in.settingId) value.Add("no id");
            else if (!DlsMemReady()) value.Add("no table");
            else if (in.stage == kDlsStageOff) value.Add("Off");
            else value.Num(in.stage);
            break;
        case 1: {
            label = "Vehicle";
            const char* n = in.cfg ? VehicleModelName(in.model) : nullptr;
            value.Add(n ? n : "none");
            break;
        }
        case 2:
            // The master switch (2026-11-01): reads the
            // persisted setting itself, not the instance — it
            // answers even with no DLS vehicle bound.
            label = "DLS";
            value.Add(DlsEnabled() ? "On" : "Off");
            break;
        default:
            break;
    }
}
void DlsMenuAdjustRow(int32_t row, int32_t dir) {
    if (row == 2) {
        // The master switch (2026-11-01): a persisted
        // tools-store toggle, flipped in place and saved on
        // the press. Not a vehicle-context row — it flips from
        // anywhere the page reaches (no instance need be
        // bound) and takes effect on the next DlsTick: off
        // restores the car to stock exactly once and the
        // runtime stands down; on resumes the stage machinery
        // exactly as it stands. (dir) is unused: any press
        // flips, like the Tools page's On/Off rows.
        ToolsStore* st = g_toolsStore;
        if (!st) return;
        st->dlsOff = st->dlsOff ? 0 : 1;
        st->Save();
        return;
    }
    DlsInstance& in = g_dls;
    if (!in.veh || !in.cfg) return; // no DLS vehicle context: inert
    // DLS Off: the lighting rows are inert with the runtime —
    // no stage steps reach the car (or the instance) until
    // the switch is back on.
    if (!DlsEnabled()) return;
    if (row == 0) {
        in.stage = DlsStageStep(in.cfg, in.stage, dir);
    }
}
void DlsMenuFooter(StrBuf& out) {
    DlsInstance& in = g_dls;
    if (!in.veh || !in.cfg) {
        out.Add("DLS: no equipped vehicle - vehicles without a DLS config "
                "are not lighting-controlled");
        return;
    }
    if (in.settingId && !DlsMemReady()) {
        out.Add(g_dlsMem.finished
                    ? "DLS: siren table not found - lighting unavailable"
                    : "DLS: locating the siren table (boot scan) - stage "
                      "changes apply when it is found");
        return;
    }
    const char* name = VehicleModelName(in.model);
    out.Add("DLS: ");
    out.Add(name ? name : "vehicle");
    out.Add(" stage ");
    if (in.stage == kDlsStageOff) out.Add("Off");
    else out.Num(in.stage);
    out.Add(" (config: ");
    DlsSelName(in.sel, out);
    out.Add(")");
}
