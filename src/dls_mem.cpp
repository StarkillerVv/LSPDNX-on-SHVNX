// LSPDNX — DLS memory backend: svc/Dm helpers, signatures, the
// scan, table access, stage application, and the fleet test.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (DLS memory sections).
#include "core.h"
#include "custody.h"
#include "dls.h"
#include "menu.h"
#include "duty.h"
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
    // Early exit (§7): the first order-0 strong of the biased
    // walk may end the scan — but only by proving the whole
    // fleet table, not just itself: the candidate and every
    // fleet block derived from it by the 0x5E8 pitch must pass
    // the §6 check in full (DmValidateTableAt). This is the
    // replacement for the full-map pass: run 9's duplicate
    // caveat was about PARTIAL copies (a setting-1 block
    // differing in one hash-like field, run 6.1) — such a
    // fragment cannot produce the other eight fleet blocks at
    // their pitches with exact headers and colors, so it fails
    // here. A candidate that fails is NOT recorded — a partial
    // copy's block must never win DlsMemBlockFor's exact-id pick
    // over the live table found later — and the scan resumes
    // past it: the worst case is the old full scan, never
    // fail-dark from a rejected candidate.
    if (order == 0 && !g_dlsMem.finished &&
        g_dmBlockCount + kSigSettings <= kDmMaxFoundBlocks) {
        if (DmValidateTableAt(block, settingId)) {
            for (int s = 0; s < kSigSettings; ++s) {
                const int32_t id = kSigIds[s];
                const int64_t delta =
                    int64_t(id - settingId) *
                    int64_t(kDmSettingBlockSize);
                DmFoundBlock& fb = g_dmBlocks[g_dmBlockCount++];
                fb.block = block + uint64_t(delta);
                fb.color0 = id == settingId ? color0Addr : 0;
                fb.settingId = id;
                fb.order = 0;
                fb.regionIdx = regionIdx;
            }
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
// The target id's block from the scan's found-blocks list (order 0
// preferred — the probe's SelectTargetBlock). If this boot's scan
// saw the table but not this id's block, the block is derived by
// the 0x5E8 pitch from the nearest found block (the table is
// contiguous, ascending ids, §5k); the verification gate below is
// what makes a derived address safe to write to.
uint64_t DlsMemBlockFor(int32_t id) {
    if (SettingIndexOfId(uint32_t(id)) < 0) return 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < g_dmBlockCount; ++i) {
            if (g_dmBlocks[i].settingId != id) continue;
            if (pass == 0 && g_dmBlocks[i].order != 0) continue;
            return g_dmBlocks[i].block;
        }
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
    if (m.apBlock && g_dlsMemSnapValid && g_dlsMemSnapId == m.apId)
        ok = DlsMemWriteSnapshotBack(m.apBlock);
    if (ok)
        ++m.restores;
    else
        m.restoreFailed = true;  // sticky: the self-test row shows it
    m.apWritten = false;
    m.diagDirty = true;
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
// Apply one mode to one id's block: every light's four record
// words are written (see DlsComposeLightWords) — except the
// white lamps above (the color rule), which are never written:
// no word of a white lamp's record is touched, in any setting,
// by any config. RotationSeq (+0x0C) likewise stays stock: no
// field of the contract writes it.
// Returns 1 = applied, 0 = table not ready (retry later),
// -1 = failed (verify gate or write fault; fail dark).
int32_t DlsMemApplyMode(int32_t id, const DlsMode& mode) {
    DlsMemState& m = g_dlsMem;
    if (!m.finished || !m.found) return 0;
    if (id <= 0 || id >= 16) return -1;
    if (g_dlsMemIdState[id] == 2) return -1;
    const uint64_t block = DlsMemBlockFor(id);
    if (!block) return -1;
    if (!g_dlsMemSnapValid || g_dlsMemSnapId != id) {
        if (!DlsMemVerifyBlock(id, block)) {
            g_dlsMemIdState[id] = 2;
            ++m.verifyFails;
            m.diagDirty = true;
            return -1;
        }
        g_dlsMemIdState[id] = 1;
        g_dlsMemSnapId = id;
        g_dlsMemSnapValid = true;
    }
    for (int32_t light = 0; light < kSigLights; ++light) {
        if (DlsMemIsWhiteLamp(id, light))
            continue; // white lamp: keeps its stock words (color rule)
        uint32_t flash = 0, phase = 0, f18 = 0, color = 0;
        DlsComposeLightWords(mode, light, g_dlsMemSnap, flash, phase,
                             f18, color);
        const uint64_t rec = block + 0x48 +
                             uint64_t(light) * kDmRecordSize;
        uint32_t rb = 0;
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
// the same id + config needs no restore-first: ApplyMode overwrites
// every record word it owns (all but the never-written white lamps).
// The stage argument is a stage NUMBER (0..3, stages[stage] 1:1)
// or kDlsStageOff for no desire (LIVELIGHTS-STAGE-PREP §1).
void DlsMemSync(bool active, const DlsCfg* cfg, int32_t stage,
                int32_t settingId) {
    DlsMemState& m = g_dlsMem;
    int32_t wantId = 0;
    const DlsMode* wantMode = nullptr;
    bool wantDefault = false;
    if (active && cfg && stage >= 0 && settingId > 0) {
        wantId = settingId;
        wantMode = &cfg->stages[stage];
        // Stage 3 is the RESERVED stock stage (§1 final model): it
        // takes the default/restore path BY NUMBER, whatever the
        // mode in the slot says — producers canonicalize the slot
        // to the stock mode (applyDefaultSiren set), and this term
        // makes the rule structural so no cfg provenance can ever
        // apply Stage 3 content.
        wantDefault = wantMode->applyDefaultSiren || stage == 3;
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
        m.apActive = true;
        m.apWritten = false;
        m.apDefault = true;
        m.apId = wantId;
        m.apStage = stage;
        m.apCfg = cfg;
        g_dlsStageLog.valid = false;  // stock-held: nothing written
        m.diagDirty = true;
        return;
    }
    if (m.failLatched && m.failId == wantId && m.failStage == stage &&
        m.failCfg == cfg)
        return;  // known-bad target; wait for a different desire
    const int32_t r = DlsMemApplyMode(wantId, *wantMode);
    if (r == 1) {
        m.apActive = true;
        m.apWritten = true;
        m.apDefault = false;
        m.apId = wantId;
        m.apStage = stage;
        m.apCfg = cfg;
        m.failLatched = false;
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
// (the original) and shipped MG code use as the gate everywhere,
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
int32_t DlsStageStep(const DlsCfg* cfg, int32_t cur, int32_t dir) {
    if (!cfg) return kDlsStageOff;
    if (cur < 0 || cur > 3) return dir < 0 ? 3 : 0; // sentinel entry
    int32_t next = (cur + dir) % 4;
    if (next < 0) next += 4;
    return next;
}
DlsInstance g_dls;

void DlsRunInstance(DlsInstance& in, int32_t now) {
    const DlsCfg& c = *in.cfg;
    const int32_t step = (now / kDlsStepMs) % 32;
    const DlsMode* mode = in.stage >= 0 ? &c.stages[in.stage] : nullptr;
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
    in.stage = kDlsStageDefault; // every car starts at Stage 3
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
    in.cfg = nullptr;
    in.model = 0;
    in.source = 0;
    in.sel = 0;
    in.stage = kDlsStageDefault; // reset to the attach state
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
// drop instead of being silently discarded. The toggle flips
// g_dleftBaseMuted, the muted state captured at the press's
// rising edge — live-derived when the siren is on (siren on +
// audio off = muted; the port's own hold-left transient is why
// the state is NOT read when the hold fires), the tracked latent
// value when it is not: the SDK has no getter for the muted flag
// under an off siren, so the plugin tracks it in
// g_dlsMutedLatent, re-synced at every rising edge the siren is
// on and at every plugin mute write (this toggle, the pullover
// Code 3 engage/restore).
constexpr int32_t kDleftHoldMs = 600;
int32_t g_dleftPressAt = 0;
bool g_dleftDown = false;
bool g_dleftConsumed = false;
bool g_dleftBaseMuted = false;
bool g_dlsMutedLatent = false;
// The siren="off" stage latch state (the runtime shell,
// DlsSirenTick, lives in the pin/siren section below; the
// state sits here because the D-pad Left machinery and the
// mod's siren consumers read the latch through the effective-
// state helpers). An Off stage NEVER disengages the siren:
// `latch` means the stage holds this vehicle audio-muted with
// has_siren_on set off via ACT_AS_IF — the system stays
// engaged and the lights burn.
struct DlsSirenRt {
    bool latch = false;        // an Off stage holds this vehicle
    bool savedMuted = false;   // toggle latent at latch entry
    bool actAsIf = true;       // last ACT_AS_IF value this runtime
                               // wrote (or the engagement-matched
                               // value it last synced to)
    bool actFailLogged = false; // the unavailable-native line ran
    Vehicle veh = 0;           // vehicle the latch belongs to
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
// The mod-internal EFFECTIVE siren state (§2, corrected
// semantics): under the Off latch the player's DLS vehicle
// reads has_siren_on = OFF even though the siren system is
// engaged (native sirenOn stays 1, the lights burn). Consumers
// reading the player's staged vehicle route their native read
// through DlsSirenEffectiveOn; reads of OTHER vehicles stay
// native (the helper only bites on the latched vehicle).
bool DlsSirenApplyLatch(bool nativeOn, bool latch) {
    return nativeOn && !latch;
}
bool DlsSirenEffectiveOn(Vehicle veh, bool nativeOn) {
    return DlsSirenApplyLatch(
        nativeOn, g_dlsSirenRt.latch && g_dlsSirenRt.veh == veh);
}
bool DlsSirenEffectiveAudioOn(Vehicle veh, bool nativeAudioOn) {
    return DlsSirenApplyLatch(
        nativeAudioOn, g_dlsSirenRt.latch && g_dlsSirenRt.veh == veh);
}
void DlsDleftCycleTap(DlsInstance& in) {
    in.stage = DlsStageStep(in.cfg, in.stage, 1);
    // Help text (his rename, 2026-10-24): "DLS: N" — the word
    // "Stage" is gone, and there is no Off post: the cycle is
    // the fixed 0-1-2-3, so a tap on a bound instance lands on
    // a stage number. The sentinel outcome (no config to step
    // in — unreachable on this bound path) names nothing: no
    // stage was entered.
    if (in.stage == kDlsStageOff) return;
    StrBuf m;
    m.Add("DLS: ");
    m.Num(in.stage);
    NotifyStage(m.buf);
}
void DlsDleftFireHold(Vehicle veh) {
    if (!g_p2n.muteSirens) return; // no write, no claim (probe)
    const bool newMuted = !g_dleftBaseMuted;
    VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(veh, newMuted);
    g_dlsMutedLatent = newMuted;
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
// off (SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON false), so game AI
// treats the car as siren-off and traffic does not yield even
// though the system is engaged; the mod's own player-vehicle
// siren consumers read the same effective state. Leaving
// restores the prior Auto behaviour EXACTLY: muted returns to
// the manual toggle's latent and ACT_AS_IF is restored to
// match engagement. Auto stages (expressly Stage 2 with no
// siren=, and Stage 3 the stock slot) are governed SOLELY by
// the manual muted-siren toggle (g_dlsMutedLatent + the
// D-pad Left hold): the stage never forces mute or unmute
// there, the Stage 3 stock restore never touches mute state,
// and the Off latch releases INTO that rule — a mute set
// before/during the Off stage is honoured; the Off latch
// never leaks forward as a permanent mute.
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
    // buffer against the game's rework is the pin's function.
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
//   latch: this runtime currently holds the vehicle on behalf
//     of an Off stage (audio muted + has_siren_on set off).
//   savedMuted: the manual toggle's latent captured when the
//     latch took (kept for the log; the exit restore uses the
//     toggle's CURRENT latent, which the shell keeps re-synced
//     around the latch — see DlsSirenTick).
//   setMuted/mutedValue: issue SET_VEHICLE_HAS_MUTED_SIRENS.
//     On the shell side the toggle's latent is never adopted
//     from the stage: on entry the stage forces the vehicle
//     muted while the latent keeps the toggle's value; on
//     exit mutedValue IS that latent.
//   setActAsIf/actAsIfValue: issue
//     SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON. Off entry/steady
//     write false (game AI treats the car as siren-off —
//     traffic must not yield — while the system stays
//     engaged); the exit restore writes the live engagement
//     (true iff the siren is on at exit). Auto stages write
//     no ACT_AS_IF besides that exit restore.
DlsSirenPlan DlsSirenStep(bool stageOff, bool latch,
                          bool savedMuted, bool manualMuted,
                          bool sirenOn) {
    DlsSirenPlan p;
    if (stageOff) {
        p.latch = true;
        // Entry and steady are the same row: mute the audio
        // and hold has_siren_on off. Re-asserted every frame
        // while the stage runs; the siren itself is never
        // written — if the system is engaged it stays engaged
        // (lights burn), and nothing here engages it either.
        p.setMuted = true;
        p.mutedValue = true;
        p.setActAsIf = true;
        p.actAsIfValue = false;
        (void)savedMuted;
        return p;
    }
    // Auto: the manual toggle owns the vehicle, solely. The
    // latch releasing writes back the toggle's CURRENT latent
    // and restores ACT_AS_IF to match engagement; nothing else
    // is written — an Auto stage never engages, mutes,
    // unmutes or writes ACT_AS_IF on its own.
    p.latch = false;
    if (latch) {
        p.setMuted = true;
        p.mutedValue = manualMuted;
        p.setActAsIf = true;
        p.actAsIfValue = sirenOn;
    }
    (void)savedMuted;
    return p;
}
// The stations.txt state line's shape, composed in one
// place so the boot self-test can pin it exactly. sirenOn /
// audioOn are the NATIVE reads; actAsIf is the value this
// runtime last wrote (or synced to); hasSirenOn is the
// EFFECTIVE state the mod and game AI see — on an Off stage
// the expected line is sirenOn=1 audioOn=0 muted=1 actAsIf=0
// hasSirenOn=0: engaged and lit, silent, treated as off.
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
// sync): one isolated function owns the Off stage's mute +
// act-as-if behaviour (§2's corrected shape). `toggleMuted`
// is the manual toggle's latent, re-synced by the caller from
// the live audio state whenever the siren is engaged and this
// runtime is not latched — the toggle's own writes are the
// only other writer of the latent. The latch state itself
// (g_dlsSirenRt) is declared with the D-pad Left machinery
// above, where the effective-state helpers read it.
void DlsSirenTick(DlsInstance& in, bool driving, int32_t now,
                  bool& toggleMuted) {
    DlsSirenRt& rt = g_dlsSirenRt;
    const bool stageOffNamed =
        in.stage >= 0 && in.stage < 3 && in.cfg &&
        in.cfg->stages[in.stage].siren == 1;
    // Fail dark: without the ACT_AS_IF native the Off stage
    // cannot set has_siren_on off, so it does NOTHING — no
    // latch, no mute write, and above all no fallback to
    // disengaging (that fallback is what killed the lights
    // in the first build). The miss is logged once.
    const bool stageOff = stageOffNamed && g_p2n.actAsIfSiren;
    if (stageOffNamed && !g_p2n.actAsIfSiren && !rt.actFailLogged) {
        rt.actFailLogged = true;
        StrBuf line;
        line.Add("siren rt: SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON "
                 "unavailable — siren=\"off\" stages inert "
                 "(no disengage fallback)");
        DlsRtLogPush(line.buf);
    }
    if (rt.latch && rt.veh != in.veh) {
        // The latched car was left behind: the latch dies
        // with its binding (nothing is written to the new
        // car by the release — it was never latched).
        rt.latch = false;
        rt.stage = -1;
        rt.stateLines = 0;
        rt.logSig = 0xFFFFFFFFu;  // the new binding's first
                                  // tick pushes its own line
        StrBuf line;
        line.Add("siren rt: latch dropped (vehicle change)");
        DlsRtLogPush(line.buf);
    }
    rt.veh = in.veh;
    const bool sirenOn = g_p2n.sirenState &&
                         VEHICLE::IS_VEHICLE_SIREN_ON(in.veh);
    const bool audioOn = sirenOn && g_p2n.sirenAudio &&
                         VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(in.veh);
    if (!rt.latch && sirenOn && g_p2n.sirenAudio)
        toggleMuted = !audioOn;  // the toggle's live truth
    const bool wasLatch = rt.latch;
    const DlsSirenPlan plan =
        DlsSirenStep(stageOff, rt.latch, rt.savedMuted,
                     toggleMuted, sirenOn);
    if (stageOff && !wasLatch) rt.savedMuted = toggleMuted;
    rt.latch = plan.latch;
    if (plan.setMuted && g_p2n.muteSirens) {
        // The write lands on the VEHICLE only: the toggle's
        // latent (toggleMuted) is the toggle's own state and
        // is never adopted from the stage — on entry the stage
        // forces the vehicle muted while the latent keeps the
        // toggle's pre-stage value (rt.savedMuted proves it);
        // on release plan.mutedValue IS the toggle's current
        // latent, so the restore is the same write.
        VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(in.veh,
                                              plan.mutedValue);
    }
    if (plan.setActAsIf && g_p2n.actAsIfSiren) {
        // has_siren_on, the AI-facing state: false under the
        // latch (traffic must not yield for the silent car),
        // restored to the live engagement on exit. The siren
        // system itself is never written by this path.
        VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(
            in.veh, plan.actAsIfValue);
        rt.actAsIf = plan.actAsIfValue;
    }
    if (!plan.setActAsIf)
        rt.actAsIf = rt.latch ? false : sirenOn;
    const bool hasSirenOn = DlsSirenApplyLatch(sirenOn, rt.latch);
    // Transition-only logging (2026-10-25 lag fix): the writes
    // above re-assert every frame BY DESIGN, so keying the push
    // on "wrote" logged the identical line on every frame of
    // an Off stage. The line now pushes only when its reported
    // outputs change (DlsSirenRtSignature); a steady stage —
    // Off or Auto — pushes nothing, and the 1 Hz state line
    // below remains the steady-state evidence. The latch-edge
    // suffixes ride the same gate: the latch bit is in the
    // signature, so an edge always changes it.
    const bool mutedShown = stageOff || rt.latch || toggleMuted;
    const uint32_t sig = DlsSirenRtSignature(
        in.stage, stageOff, rt.latch, sirenOn, audioOn,
        mutedShown, rt.actAsIf, hasSirenOn, toggleMuted);
    if (sig != rt.logSig) {
        rt.logSig = sig;
        StrBuf line;
        line.Add("siren rt: stage=");
        line.Num(in.stage);
        line.Add(stageOff ? " off" : " auto");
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
        line.Add(stageOff ? "stage-off" : "toggle");
        line.Add(rt.latch && !wasLatch ? " latched"
                 : !rt.latch && wasLatch ? " released"
                                         : "");
        DlsRtLogPush(line.buf);
        rt.stage = in.stage;
    }
    // The periodic state line (1 Hz, capped at 120 per stage
    // episode): the acceptance evidence — while an Off stage
    // runs, the expected line is sirenOn=1 audioOn=0 muted=1
    // actAsIf=0 hasSirenOn=0 with owner=stage-off (system
    // engaged, lights burning, audio muted, AI-facing state
    // off); on Auto stages (2 and 3 expressly) owner=toggle
    // and muted is the toggle's own state, so his log can
    // tell who holds the siren on every stage.
    if (rt.stateStage != in.stage) {
        rt.stateStage = in.stage;
        rt.stateLines = 0;
    }
    if ((rt.stateLines == 0 || now - rt.lastStateAt >= 1000) &&
        rt.stateLines < 120) {
        StrBuf line;
        DlsSirenStateLine(line, in.stage, sirenOn, audioOn,
                          stageOff || rt.latch || toggleMuted,
                          rt.actAsIf, hasSirenOn, toggleMuted,
                          stageOff);
        DlsRtLogPush(line.buf);
        rt.lastStateAt = now;
        ++rt.stateLines;
        rt.stage = in.stage;
    }
    (void)driving;
}

// Either placement session active (StopPlace's g_place.active,
// TM's g_tm.placing) — the DLS / headlight classifiers'
// stand-down term (AUDIT-I F2, 2026-10-20). Forward-declared
// here in the CompShellOpen() style: both placement globals
// live far below this section, so the predicate is defined
// under the TM globals, where both are visible.
bool PlacementActive();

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
    if (in.veh && !ENTITY::DOES_ENTITY_EXIST(in.veh)) {
        DlsPinStandDown();
        g_dlsSirenRt.latch = false;  // its car is gone
        DlsMemReleaseAll(); // the written block outlives the car
        in.veh = 0;
        in.cfg = nullptr;
        in.model = 0;
        in.source = 0;
        in.sel = 0;
        in.stage = kDlsStageDefault; // reset to the attach state
        in.settingId = 0;
        in.indState = 0xFF;
        // A D-pad Left press in progress dies with its vehicle —
        // the one press the tap/hold contract drops (nothing left
        // to act on); clearing here also keeps a stale press from
        // classifying against the next instance.
        g_dleftDown = false;
        g_dleftConsumed = false;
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
    const int32_t now = MISC::GET_GAME_TIMER();
    // D-pad Left carries two controls (driver only, menu closed):
    // a TAP cycles the stage (the fixed 0-1-2-3 cycle,
    // wrapping; DLS.ini's CYCLE_STAGES binding, as before)
    // and a HOLD is StarkillerVv's mute/unmute
    // toggle for the siren. Classification is by measured press
    // duration (rising-edge sample to release sample): shorter
    // than kDleftHoldMs = tap (the cycle fires on release — a tap
    // is only known to be a tap once it has ended); at/past it =
    // hold (the toggle fires at the threshold crossing while
    // still held, or at the release if the crossing fell between
    // the last down-sample and the release — the same press can
    // never classify two ways). The toggle flips the state read
    // at the PRESS edge, deliberately: this port's own hold-left
    // behavior mutes the siren sound while the button is held,
    // so a read taken when the hold fires could already be the
    // game's transient and would invert the toggle. The toggle
    // fires with the siren on OR off — off, it writes the latent
    // muted flag (tracked in g_dlsMutedLatent). Only the muted
    // flag is ever written — the siren's on/off state is
    // untouched. Context lost mid-press (the gate below drops:
    // menu opens, the player leaves or the instance rebinds) is
    // NOT a silent discard: the press is classified at the drop
    // by its duration-so-far and fires its one action against the
    // bound instance. The single exception is the vehicle ceasing
    // to exist mid-press (the detach above clears the state) —
    // there is nothing left to act on.
    // Placement terms (AUDIT-I F2, 2026-10-20): both placement
    // sessions (StopPlace's g_place.active, TM's g_tm.placing)
    // are reachable seated — the normal case — and their editors
    // claim the pad, so the classifier stands down for the whole
    // session: no stage cycle, no mute hold. The terms live in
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
        if (!g_welcomeGate && !PlacementActive() &&
            g_dleftDown && !g_dleftConsumed) {
            if (now - g_dleftPressAt >= kDleftHoldMs)
                DlsDleftFireHold(in.veh);
            else
                DlsDleftCycleTap(in);
        }
        g_dleftDown = false;
        g_dleftConsumed = false;
    } else {
        // LB held masks the press: LB + D-pad Left is the
        // Pullover menu's opener chord (section 28; it was
        // the Traffic Stop menu's for a day under the section
        // 25.4 swap), so a bumper-held Left is never a stage
        // tap or a mute hold — the same LB term StopPadJust
        // carries for the LB + Right backup chord and
        // HeadlightTick for its own press.
        const bool down = CtrlDown(kCtrlLeft) && !CtrlDown(kCtrlLb);
        if (down && !g_dleftDown) {
            g_dleftDown = true;
            g_dleftConsumed = false;
            g_dleftPressAt = now;
            const bool sirenOnNative = g_p2n.sirenState &&
                                 VEHICLE::IS_VEHICLE_SIREN_ON(cur);
            // The manual latent re-syncs from the EFFECTIVE
            // state: under a siren="off" stage latch the audio
            // reads off because the STAGE muted it — adopting
            // that as the toggle's latent would corrupt the
            // value the latch exit must restore, so a latched
            // press keeps the tracked latent instead.
            if (DlsSirenEffectiveOn(cur, sirenOnNative) &&
                g_p2n.sirenAudio) {
                g_dleftBaseMuted =
                    !DlsSirenEffectiveAudioOn(
                        cur, VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(cur));
                g_dlsMutedLatent = g_dleftBaseMuted;
            } else {
                g_dleftBaseMuted = g_dlsMutedLatent;
            }
        } else if (down && !g_dleftConsumed &&
                   now - g_dleftPressAt >= kDleftHoldMs) {
            g_dleftConsumed = true; // the hold fires once, here
            DlsDleftFireHold(cur);
        } else if (!down && g_dleftDown) {
            g_dleftDown = false;
            if (!g_dleftConsumed) {
                if (now - g_dleftPressAt >= kDleftHoldMs)
                    DlsDleftFireHold(cur); // crossed between samples
                else
                    DlsDleftCycleTap(in);
            }
        }
    }
    // The stage's siren pattern lives in the settings table now:
    // reconcile the memory backend with the instance's desire (this
    // is where a stage change becomes table writes, and where
    // the no-stage sentinel / detach becomes a restore), then step
    // the special
    // lights that have no table slots.
    if (!g_sceneSirenOwnsSync)
        DlsMemSync(true, in.cfg, in.stage, in.settingId);
    // The v23 runtimes (after the sync, so both key off the
    // stage the backend just applied): the siren runtime
    // (§2, corrected — an Off stage mutes + sets has_siren_on
    // off and latches, the siren system itself untouched;
    // Auto stages are the manual toggle's alone) and the
    // buffer pin (engages on the applied stage's master +
    // pin slot, with its normal BeatNumber gate on every
    // stage — the siren stays engaged under the Off latch).
    // While the scene audition owns the sync, both stand
    // down with it.
    if (!g_sceneSirenOwnsSync) {
        DlsSirenTick(in, driving && cur == in.veh, now,
                     g_dlsMutedLatent);
        DlsPinTick(in, driving && cur == in.veh);
    } else {
        DlsPinStandDown();
    }
    DlsRunInstance(in, now);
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
// interacts with the traffic-stop machinery, the fleet test, or
// the D-pad Left stage/mute scheme: disjoint control id, disjoint
// state, and its gate (driving, menu closed) excludes the fleet
// test's menu-open walk outright. Fail-safe: the handler arms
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
constexpr int32_t kDlsMenuRows = 4;
int32_t DlsMenuRowCount() { return kDlsMenuRows; }
// Display name of a config selection (the Config row's value and
// the cycle's feed lines).
void DlsSelName(int32_t sel, StrBuf& out) {
    if (sel == 1) out.Add("Embedded");
    else if (sel == 2) out.Add("SD file");
    else if (sel >= 3 && sel <= 12) {
        out.Add("Extra ");
        out.Num(sel - 2);
    } else if (sel >= 13 && sel <= 22) {
        out.Add("Livelights ");
        out.Num(sel - 12);
    } else out.Add("none");
}
// Config row cycling (StarkillerVv, 2026-10-18): step the bound
// model's selection in the fixed order Embedded -> SD slot 1 ->
// Extra 1..10 -> Livelights 1..10 -> back to Embedded, over the
// slots that EXIST for
// this model (DlsProbeSlots, probed once per model). A slot whose
// file exists but does not parse is stepped over and named in the
// feed. The new pick is persisted per model and applied live: the
// instance's config object changes, so DlsMemSync restores the
// current table application on its next tick and the stage lands
// at 0. Landing on the selection already in effect (wrapping the
// full circle, or making a default-resolved source explicit)
// changes nothing but the stored pick.
void DlsCycleConfig(DlsInstance& in, int32_t dir) {
    const char* name = VehicleModelKey(in.model);
    if (!name) return;
    const DlsSlotMap& map = DlsProbeSlots(in.model, name);
    int32_t next = in.sel;
    int32_t skippedSel = 0;
    for (int32_t step = 0; step < 22; ++step) {
        next += dir;
        if (next > 22) next = 1;
        if (next < 1) next = 22;
        if (next == in.sel) break; // full circle: nowhere to go
        const uint32_t bit = 1u << (next - 1);
        if (map.avail & bit) break;
        if ((map.broken & bit) && !skippedSel) skippedSel = next;
    }
    if (skippedSel) {
        StrBuf m;
        m.Add("DLS: ");
        DlsSelName(skippedSel, m);
        m.Add(" config invalid - skipped");
        Notify(m.buf);
    }
    if (next == in.sel) return;
    if (g_dlsPickStore) g_dlsPickStore->Set(in.model, next);
    int32_t src = 0, sel = 0;
    const DlsCfg* cfg = DlsResolve(in.model, src, sel);
    if (!cfg) return; // unreachable: a config is in effect now
    in.source = src;
    in.sel = sel;
    if (cfg != in.cfg) {
        in.cfg = cfg;
        // A config change re-presents the car at its default
        // stage — the launch rule extended in-session (flagged
        // for StarkillerVv's veto, 2026-10-24). DlsMemSync
        // applies it live.
        in.stage = kDlsStageDefault;
    }
    StrBuf m;
    m.Add("DLS config: ");
    DlsSelName(sel, m);
    Notify(m.buf);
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
        case 1:
            label = "Config";
            if (!in.cfg) value.Add("none");
            else DlsSelName(in.sel, value);
            break;
        case 2: {
            label = "Vehicle";
            const char* n = in.cfg ? VehicleModelName(in.model) : nullptr;
            value.Add(n ? n : "none");
            break;
        }
        case 3:
            label = "Fleet Test";
            FleetTestRowValue(value);
            break;
        default:
            break;
    }
}
void DlsMenuAdjustRow(int32_t row, int32_t dir) {
    if (FleetTestActive()) return; // the fleet test owns the page
    DlsInstance& in = g_dls;
    if (!in.veh || !in.cfg) return; // no DLS vehicle context: inert
    if (row == 0) {
        in.stage = DlsStageStep(in.cfg, in.stage, dir);
    } else if (row == 1) {
        DlsCycleConfig(in, dir);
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

// ---------- DLS fleet test ----------------------------------------------------
// StarkillerVv's idea (2026-10-18): an automated per-car test that walks
// every DLS fleet model through the ordinary stage machinery, so a
// per-id regression (the == 220 verify gate would have failed this in
// one run) surfaces as a report instead of a silent dark car. Started
// from the DLS page's Fleet Test row (A); runs with the menu open —
// closing the menu (B or LB+Up) aborts.
//
// Per model: the previous car is retired FIRST (the player steps out
// via a coordinate warp and the car is deleted — spawns never stack
// onto or queue behind the car they replace), the model is loaded
// with the staged REQUEST_MODEL + deadline discipline, and the car is
// spawned at the first CLEAR spot in a ring of candidates distributed
// around the player (front / sides / back at three distances), sized
// by the model's real dimensions. No clear spot = spawn=NOROOM, a
// distinct outcome from LOADFAIL. The player is warped in, the siren
// runs MUTED, and stages 1 -> 2 -> 3 -> 0 are driven through
// g_dls.stage exactly like the D-pad / menu path — DlsMemSync does
// the writes, and the backend's verify / snapshot gates stay exactly
// as they are; the test only samples the counters around the walk.
// Leaving the car mid-walk pauses the test for up to 10 s.
//
// End state (complete or aborted): stage 0 restored, the test car
// deleted, and a fresh police Stanier spawned at a clear spot with
// the player in it (the state his save starts in). The full record
// lands in settings/lspdnx-fleettest.txt, overwritten as the test
// progresses.
//
// riot2 (the RCV) rides along as a spawn-only census at walk index
// 16: its DLC is not loaded in the port, so the expected outcome is
// `riot2 spawn=LOADFAIL EXPECTED (DLC not loaded)` — recorded, never
// scored in the PASS n/16. If it ever loads, the spawn is proven and
// the car deleted again; riot2 has no DLS setting, so no stage walk
// either way.
constexpr int32_t kFtLoadMs = 5000;   // staged model load deadline
constexpr int32_t kFtAttachMs = 3000; // DLS instance attach deadline
constexpr int32_t kFtDwellMs = 1200;  // per-stage dwell
constexpr int32_t kFtStage0Ms = 700;  // stage-0 restore settle
constexpr int32_t kFtSettleMs = 600;  // end-state stage-0 settle
constexpr int32_t kFtPauseAbortMs = 10000;
constexpr int32_t kFleetTestCount = 16;
constexpr int32_t kFleetCensusIdx = 16; // riot2 rides at walk index 16
static const char* const kFleetTestOrder[kFleetTestCount] = {
    "police",     "police2",   "police3", "police4",  "policeb",
    "policet",    "policeold1", "policeold2", "sheriff", "sheriff2",
    "fbi",        "fbi2",      "riot",    "pranger",  "ambulance",
    "firetruk",
};
enum FtPhase : int32_t {
    kFtIdle = 0,
    kFtLoad,
    kFtAttach,
    kFtStage,
    kFtStage0,
    kFtEndSettle,
    kFtEndLoad,
};
struct FleetTestState {
    bool active = false;
    bool aborted = false;
    int32_t phase = kFtIdle;
    int32_t idx = 0; // walk index: 0..15 models, 16 = riot2 census
    uint32_t wantModel = 0;
    Vehicle veh = 0; // the one test-owned vehicle (0 between models)
    int32_t deadline = 0;
    int32_t stage = 0; // stage being dwelled (1..3)
    const DlsCfg* walkCfg = nullptr;
    int32_t settingId = 0;
    int32_t source = 0;
    int32_t rate = -1;
    bool spawnOk = false;
    // counter samples: model baseline + per-stage baseline
    int32_t baseApplies = 0, baseRestores = 0, baseVfail = 0;
    int32_t stageApplies = 0, stageVfail = 0;
    bool stageWrote = false; // any stage of this model wrote the table
    char stageRes[3][12] = {};
    // pause overlay (player out of the test car mid-walk)
    bool paused = false;
    int32_t pauseStart = 0;
    int32_t pauseRemaining = 0;
    int32_t endRetries = 0;
    // results
    int32_t passCount = 0;
    StrBuf failedList; // "police3, riot" (comma-joined)
    StrBufT<3200> report; // the whole fleettest.txt text
    StrBufT<64> lastSummary; // menu row value after a run
    char census[64] = ""; // riot2 outcome, for the summary line
};
FleetTestState g_fleetTest;

void FtCopy(char* dst, int32_t cap, const char* src) {
    int32_t i = 0;
    for (; src[i] && i < cap - 1; ++i) dst[i] = src[i];
    dst[i] = '\0';
}
// Progress feed: the same single-line rule as the stage feed — one
// fleet line at a time, each post retiring the previous one.
int32_t g_fleetFeedHandle = 0;
bool g_fleetFeedPosted = false;
void FleetNotify(const char* text) {
    if (g_fleetFeedPosted && ThefeedRemoveReady())
        HUD::THEFEED_REMOVE_ITEM(g_fleetFeedHandle);
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    g_fleetFeedHandle =
        HUD::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, true);
    g_fleetFeedPosted = true;
}
uint32_t FleetModelHash(const char* name) {
    for (const auto& e : kVehicleNames)
        if (XmlStrEq(e.name, name)) return e.hash;
    return 0;
}
void FleetWriteReport() {
    FleetTestState& t = g_fleetTest;
    (void)scriptSaveFile("fleettest.txt", t.report.buf,
                         size_t(t.report.len));
}
void FleetNoteFailed(const char* name) {
    FleetTestState& t = g_fleetTest;
    if (t.failedList.len) t.failedList.Add(", ");
    t.failedList.Add(name);
}
// One fielded result line, appended to the report (which is then
// overwritten to settings/): the shape StarkillerVv reads back.
void FleetAppendLine(const char* name, int32_t id, const char* spawn,
                     const char* cfg, int32_t rate, const char* s1,
                     const char* s2, const char* s3, const char* restore,
                     const char* verdict) {
    FleetTestState& t = g_fleetTest;
    t.report.Add(name);
    t.report.Add(" id=");
    t.report.Num(id);
    t.report.Add(" spawn=");
    t.report.Add(spawn);
    t.report.Add(" cfg=");
    t.report.Add(cfg);
    t.report.Add(" rate=");
    if (rate >= 0) t.report.Num(rate); else t.report.Add("-");
    t.report.Add(" s1=");
    t.report.Add(s1);
    t.report.Add(" s2=");
    t.report.Add(s2);
    t.report.Add(" s3=");
    t.report.Add(s3);
    t.report.Add(" restore=");
    t.report.Add(restore);
    t.report.Add(" ");
    t.report.Add(verdict);
    t.report.Add("\n");
    FleetWriteReport();
}

// ----- placement: the clear-spot search ---------------------------------------
// Freestanding sqrt (no libm in this link; same reason the door
// raycast carries polynomial sin/cos). Five Newton steps from a
// coarse seed are far past the precision a spawn radius needs.
float FtSqrt(float v) {
    if (v <= 0.0f) return 0.0f;
    float r = v > 1.0f ? v : 1.0f;
    for (int i = 0; i < 5; ++i) r = 0.5f * (r + v / r);
    return r;
}
// The model's footprint radius: half the horizontal diagonal of its
// real dimensions, so the biggest cars (firetruk, riot) ask for the
// most room. Falls back to a generic car radius when the dimensions
// native is unavailable or returns a degenerate box.
float FleetModelRadius(uint32_t model) {
    if (g_p2n.modelDims) {
        Vector3 mn, mx;
        MISC::GET_MODEL_DIMENSIONS(model, &mn, &mx);
        const float hx = (mx.x - mn.x) * 0.5f;
        const float hy = (mx.y - mn.y) * 0.5f;
        if (hx > 0.1f && hy > 0.1f) return FtSqrt(hx * hx + hy * hy);
    }
    return 3.0f;
}
// A candidate is clear when nothing (vehicle, ped, object) is inside
// the footprint circle and the ground there is at the player's own
// level (no bridge decks, rooftops or drops). Unavailable probes
// degrade the check to whatever remains, per the codebase's rule.
bool FleetSpotClear(float x, float y, float zHint, float r, float pz,
                    float& gzOut) {
    const Vector3 c = MakeVec(x, y, zHint);
    if (g_p2n.nearVeh && VEHICLE::IS_ANY_VEHICLE_NEAR_POINT(c, r))
        return false;
    if (g_p2n.nearPed && PED::IS_ANY_PED_NEAR_POINT(c, r))
        return false;
    if (g_p2n.nearObj && OBJECT::IS_ANY_OBJECT_NEAR_POINT(c, r, false))
        return false;
    gzOut = pz;
    if (g_p2n.groundZ) {
        float gz = 0.0f;
        if (!MISC::GET_GROUND_Z_FOR_3D_COORD(c, &gz, false, false))
            return false;
        float dz = gz - pz;
        if (dz < 0.0f) dz = -dz;
        if (dz > 3.5f) return false;
        gzOut = gz;
    }
    return true;
}
// Candidate directions around the player, in (forward, right) unit
// space, preference order: front, the front diagonals, the sides,
// the back diagonals, the back — successive cars distribute around
// him instead of lining up nose-to-tail down one forward lane.
static const float kFtDirF[8] = {1.0f,  0.7071f,  0.7071f, 0.0f,
                                 0.0f, -0.7071f, -0.7071f, -1.0f};
static const float kFtDirR[8] = {0.0f,  0.7071f, -0.7071f, 1.0f,
                                 -1.0f, 0.7071f, -0.7071f, 0.0f};
// Probe the ring (8 directions x 3 distances) and spawn the model at
// the first clear candidate. Post-spawn sanity — the car must still
// be near its candidate and at ground level after being put on the
// ground — guards against a bad landing: that candidate's car is
// deleted and the search moves on, so a failed placement never
// leaves a half-spawned entity behind. Returns the vehicle, or 0;
// anyClear reports whether at least one candidate probed clear, the
// NOROOM (nothing clear) vs CREATEFAIL (clear, but no spawn) split.
Vehicle FleetSpawnClear(Ped ped, uint32_t model, bool& anyClear) {
    anyClear = false;
    const float r = FleetModelRadius(model);
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, true);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(ped);
    const float hd = ENTITY::GET_ENTITY_HEADING(ped);
    static const float kFtRing[3] = {3.5f, 8.0f, 14.0f}; // + r each
    for (int32_t ring = 0; ring < 3; ++ring) {
        const float dist = r + kFtRing[ring];
        for (int32_t d = 0; d < 8; ++d) {
            const float ox = fw.x * kFtDirF[d] + fw.y * kFtDirR[d];
            const float oy = fw.y * kFtDirF[d] - fw.x * kFtDirR[d];
            const float cx = pp.x + ox * dist;
            const float cy = pp.y + oy * dist;
            float gz = pp.z;
            if (!FleetSpotClear(cx, cy, pp.z + 2.0f, r, pp.z, gz))
                continue;
            anyClear = true;
            Vehicle nv = VEHICLE::CREATE_VEHICLE(
                model, MakeVec(cx, cy, gz), hd, false, false, false);
            if (!nv) continue;
            if (g_p2n.groundVeh)
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(nv, 5.0f);
            if (g_p2n.mission)
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(nv, true, true);
            const Vector3 vp = ENTITY::GET_ENTITY_COORDS(nv, true);
            const float dx = vp.x - cx, dy = vp.y - cy, dz = vp.z - gz;
            if (dx * dx + dy * dy > (r + 4.0f) * (r + 4.0f) ||
                dz > 3.0f || dz < -3.0f) {
                Vehicle dv = nv;
                if (g_p2n.delVeh) ENTITY::DELETE_VEHICLE(&dv);
                continue;
            }
            return nv;
        }
    }
    return 0;
}

// ----- vehicle lifecycle --------------------------------------------------------
// Delete a vehicle the test is done with, following the garage's
// discipline: shut the DLS instance down first if it is attached
// (restores any written block), and drop the garage's tracking if
// this was the LSPDNX vehicle.
void FleetDeleteVehicle(Vehicle v) {
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    if (g_dls.veh == v) DlsShutdownInstance(g_dls);
    if (g_garage.vehicle == v) {
        g_garage.vehicle = 0;
        g_garage.model = 0;
    }
    Vehicle dv = v;
    if (g_p2n.delVeh) ENTITY::DELETE_VEHICLE(&dv);
}
// Put the player on foot beside the car (a trainer-style coordinate
// warp out of the seat) so the car can be deleted unoccupied: the
// test deletes the previous car BEFORE spawning the next one, and
// never deletes a car with the player inside it.
void FleetStepOut(Ped ped, Vehicle veh) {
    if (OfficerVehicle(ped) != veh)
        return;
    const Vector3 vp = ENTITY::GET_ENTITY_COORDS(veh, true);
    const Vector3 fw = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
    const float d =
        FleetModelRadius(uint32_t(ENTITY::GET_ENTITY_MODEL(veh))) + 2.0f;
    // Right of the car: right = (fw.y, -fw.x) for a z-up frame.
    if (g_p2n.setCoords)
        ENTITY::SET_ENTITY_COORDS(ped,
                                  MakeVec(vp.x + fw.y * d, vp.y - fw.x * d,
                                          vp.z),
                                  false, false, false, true);
}
// Step out of the current test car (if any) and delete it. Between
// models the test owns no car at all.
void FleetRetireCurrent() {
    FleetTestState& t = g_fleetTest;
    if (!t.veh) return;
    Ped ped = 0;
    if (PlayerReady(ped)) FleetStepOut(ped, t.veh);
    FleetDeleteVehicle(t.veh);
    t.veh = 0;
}

// ----- run flow -----------------------------------------------------------------
void FleetBeginEnd() {
    FleetTestState& t = g_fleetTest;
    if (g_dls.veh == t.veh && t.veh) g_dls.stage = kDlsStageOff;
    t.deadline = MISC::GET_GAME_TIMER() + kFtSettleMs;
    t.phase = kFtEndSettle;
}
void FleetFinalize() {
    FleetTestState& t = g_fleetTest;
    if (t.aborted) t.report.Add("ABORTED ");
    t.report.Add("PASS ");
    t.report.Num(t.passCount);
    t.report.Add("/16 failed: ");
    t.report.Add(t.failedList.len ? t.failedList.buf : "none");
    t.report.Add(" | riot2 census: ");
    t.report.Add(t.census[0] ? t.census : "not run");
    t.report.Add("\n");
    FleetWriteReport();
    t.lastSummary.len = 0;
    t.lastSummary.buf[0] = '\0';
    t.lastSummary.overflowed = false;
    if (t.aborted) t.lastSummary.Add("aborted ");
    else t.lastSummary.Add("PASS ");
    t.lastSummary.Num(t.passCount);
    t.lastSummary.Add("/16");
    StrBuf m;
    m.Add(t.aborted ? "Fleet test aborted: " : "Fleet test done: ");
    m.Num(t.passCount);
    m.Add("/16 PASS");
    Notify(m.buf);
    t.active = false;
    t.phase = kFtIdle;
    t.veh = 0;
}
void FleetBeginLoad() {
    FleetTestState& t = g_fleetTest;
    const char* name =
        t.idx == kFleetCensusIdx ? "riot2" : kFleetTestOrder[t.idx];
    t.wantModel = FleetModelHash(name);
    t.spawnOk = false;
    t.walkCfg = nullptr;
    t.settingId = 0;
    t.source = 0;
    t.rate = -1;
    t.stageWrote = false;
    t.paused = false;
    for (int32_t i = 0; i < 3; ++i) FtCopy(t.stageRes[i], 12, "-");
    STREAMING::REQUEST_MODEL(t.wantModel);
    t.deadline = MISC::GET_GAME_TIMER() + kFtLoadMs;
    t.phase = kFtLoad;
    StrBuf m;
    if (t.idx == kFleetCensusIdx) {
        m.Add("Fleet test census: riot2");
    } else {
        m.Add("Fleet test ");
        m.Num(t.idx + 1);
        m.Add("/16 ");
        m.Add(name);
    }
    FleetNotify(m.buf);
}
void FleetEnterStage0() {
    FleetTestState& t = g_fleetTest;
    if (g_dls.veh == t.veh) g_dls.stage = kDlsStageOff;
    t.deadline = MISC::GET_GAME_TIMER() + kFtStage0Ms;
    t.phase = kFtStage0;
}
void FleetEnterStage(int32_t s) {
    FleetTestState& t = g_fleetTest;
    t.stage = s;
    t.stageApplies = g_dlsMem.applies;
    t.stageVfail = g_dlsMem.verifyFails;
    if (g_dls.veh == t.veh) g_dls.stage = s;
    t.deadline = MISC::GET_GAME_TIMER() + kFtDwellMs;
    t.phase = kFtStage;
}
void FleetEvalStage() {
    FleetTestState& t = g_fleetTest;
    const int32_t s = t.stage;
    const int32_t dA = g_dlsMem.applies - t.stageApplies;
    const int32_t dV = g_dlsMem.verifyFails - t.stageVfail;
    const char* res;
    if (dV > 0) {
        res = "VFAIL";
    } else if (t.walkCfg && t.walkCfg->stages[s].applyDefaultSiren) {
        // The legitimate exception: an apply-default stage holds the
        // stock block — nothing to apply, nothing to count.
        res = "DEFAULT";
    } else if (dA > 0) {
        res = "OK";
    } else {
        res = "NOAPPLY";
    }
    if (dA > 0) t.stageWrote = true;
    FtCopy(t.stageRes[s - 1], 12, res);
    if (dV > 0) {
        for (int32_t i = s; i < 3; ++i) FtCopy(t.stageRes[i], 12, "SKIP");
        FleetEnterStage0();
    } else if (s < 3) {
        FleetEnterStage(s + 1);
    } else {
        FleetEnterStage0();
    }
}
void FleetNext() {
    FleetTestState& t = g_fleetTest;
    ++t.idx;
    if (t.idx <= kFleetCensusIdx) FleetBeginLoad();
    else FleetBeginEnd();
}
// Stage-0 settle expired: score the model, write its line, retire
// its car (step out + delete) and move on.
void FleetFinishModel() {
    FleetTestState& t = g_fleetTest;
    const char* name = kFleetTestOrder[t.idx];
    const bool restoreOk =
        !t.stageWrote || (g_dlsMem.restores - t.baseRestores) > 0;
    bool pass = t.spawnOk && t.walkCfg && t.settingId > 0 && restoreOk;
    for (int32_t i = 0; i < 3; ++i)
        if (!XmlStrEq(t.stageRes[i], "OK") &&
            !XmlStrEq(t.stageRes[i], "DEFAULT"))
            pass = false;
    if (pass) ++t.passCount;
    else FleetNoteFailed(name);
    FleetAppendLine(name, t.settingId, "OK",
                    t.source == 1   ? "sd"
                    : t.source == 2 ? "embedded"
                    : t.source == 3 ? "extra"
                    : t.source == 4 ? "livelights"
                                    : "none",
                    t.rate, t.stageRes[0], t.stageRes[1], t.stageRes[2],
                    restoreOk ? "OK" : "FAIL", pass ? "PASS" : "FAIL");
    FleetRetireCurrent();
    FleetNext();
}
void FleetAbort() {
    FleetTestState& t = g_fleetTest;
    if (!t.active || t.aborted) return;
    t.aborted = true;
    t.paused = false;
    // A model caught mid-walk gets its line marked ABORTED; a model
    // still in its load phase never spawned, so it gets no line.
    if (t.idx < kFleetTestCount && t.spawnOk) {
        const char* name = kFleetTestOrder[t.idx];
        const int32_t id =
            t.settingId > 0 ? t.settingId : DlsSettingIdForModel(name);
        FleetAppendLine(name, id, "OK",
                        t.source == 1   ? "sd"
                        : t.source == 2 ? "embedded"
                        : t.source == 3 ? "extra"
                        : t.source == 4 ? "livelights"
                                        : "-",
                        t.rate, t.stageRes[0], t.stageRes[1],
                        t.stageRes[2], "-", "ABORTED");
        FleetNoteFailed(name);
    }
    FleetBeginEnd();
}
void FleetTestStart() {
    FleetTestState& t = g_fleetTest;
    if (t.active) return;
    ProbePhase2Natives();
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    if (!DlsMemReady()) {
        Notify("Fleet test: table not located yet");
        return;
    }
    if (!g_p2n.warpPed || !g_p2n.createVeh || !g_p2n.setCoords) {
        Notify("Fleet test: vehicle natives unavailable");
        return;
    }
    if (g_p2n.cutscene && CUTSCENE::IS_CUTSCENE_ACTIVE()) {
        Notify("Fleet test: not during a cutscene");
        return;
    }
    Vehicle cur = OfficerVehicle(ped);
    if (cur && ENTITY::GET_ENTITY_SPEED(cur) > 1.0f) {
        Notify("Fleet test: stop the vehicle first");
        return;
    }
    // Reset the run (lastSummary keeps the previous run's result
    // until this one finalizes).
    t.active = true;
    t.aborted = false;
    t.paused = false;
    t.idx = 0;
    t.veh = 0;
    t.passCount = 0;
    t.failedList.len = 0;
    t.failedList.buf[0] = '\0';
    t.failedList.overflowed = false;
    FtCopy(t.census, int32_t(sizeof(t.census)), "not run");
    t.report.len = 0;
    t.report.buf[0] = '\0';
    t.report.overflowed = false;
    t.report.Add("LSPDNX fleet test (phase 2)\n");
    t.report.Add("table=found anchor=");
    t.report.Num(g_dlsMem.anchorId);
    t.report.Add("@");
    t.report.Hex64(g_dlsMem.anchorBlock);
    t.report.Add(" blocks=");
    t.report.Num(g_dmBlockCount);
    t.report.Add("\nstart applies=");
    t.report.Num(g_dlsMem.applies);
    t.report.Add(" restores=");
    t.report.Num(g_dlsMem.restores);
    t.report.Add(" vfail=");
    t.report.Num(g_dlsMem.verifyFails);
    t.report.Add("\n");
    FleetWriteReport();
    // His pre-test car goes first (his save spawns him in a Stanier):
    // step out and delete it; the end state replaces it with a fresh
    // one. Then the walk starts at model 1.
    if (cur) {
        FleetStepOut(ped, cur);
        FleetDeleteVehicle(cur);
    }
    FleetBeginLoad();
}
bool FleetTestActive() { return g_fleetTest.active; }
void FleetTestRowValue(StrBuf& out) {
    FleetTestState& t = g_fleetTest;
    if (t.active) {
        out.Add("running ");
        out.Num(t.idx < kFleetTestCount ? t.idx + 1 : kFleetTestCount);
        out.Add("/16");
    } else if (t.lastSummary.len) {
        out.Add(t.lastSummary.buf);
    } else {
        out.Add("press A");
    }
}
void FleetTestTick() {
    FleetTestState& t = g_fleetTest;
    if (!t.active) return;
    const int32_t now = MISC::GET_GAME_TIMER();
    // Closing the menu (B or LB+Up) aborts — except once the end
    // sequence is already running, which always completes.
    if (t.phase != kFtEndSettle && t.phase != kFtEndLoad &&
        !g_menu.open) {
        FleetAbort();
        return;
    }
    // Pause overlay: out of the test car mid-walk, the walk freezes
    // (the stage stays applied — the machinery owns it); back in the
    // car resumes, 10 s out aborts.
    if ((t.phase == kFtAttach || t.phase == kFtStage ||
         t.phase == kFtStage0) &&
        t.veh) {
        Ped ped = 0;
        Vehicle cur = 0;
        if (PlayerReady(ped)) cur = OfficerVehicle(ped);
        if (cur != t.veh) {
            if (!t.paused) {
                t.paused = true;
                t.pauseStart = now;
                t.pauseRemaining = t.deadline - now;
                if (t.pauseRemaining < 0) t.pauseRemaining = 0;
                FleetNotify("Fleet test paused - re-enter the test car");
            }
            if (now - t.pauseStart > kFtPauseAbortMs) FleetAbort();
            return;
        }
        if (t.paused) {
            t.paused = false;
            t.deadline = now + t.pauseRemaining;
        }
    }
    bool anyClear = false;
    switch (t.phase) {
        case kFtLoad: {
            if (STREAMING::HAS_MODEL_LOADED(t.wantModel)) {
                Ped ped = 0;
                Vehicle nv = 0;
                if (PlayerReady(ped))
                    nv = FleetSpawnClear(ped, t.wantModel, anyClear);
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(t.wantModel);
                if (t.idx == kFleetCensusIdx) {
                    if (nv) {
                        Vehicle dv = nv;
                        if (g_p2n.delVeh) ENTITY::DELETE_VEHICLE(&dv);
                        t.report.Add("riot2 spawn=OK (model present - "
                                     "census only, no DLS stage walk)\n");
                        FtCopy(t.census, int32_t(sizeof(t.census)),
                               "present");
                    } else if (anyClear) {
                        t.report.Add("riot2 spawn=CREATEFAIL (model "
                                     "present - census only)\n");
                        FtCopy(t.census, int32_t(sizeof(t.census)),
                               "present (no spawn)");
                    } else {
                        t.report.Add("riot2 spawn=NOROOM (model present "
                                     "- census only)\n");
                        FtCopy(t.census, int32_t(sizeof(t.census)),
                               "present (no room)");
                    }
                    FleetWriteReport();
                    FleetBeginEnd();
                } else if (nv) {
                    if (g_p2n.warpPed)
                        PED::SET_PED_INTO_VEHICLE(ped, nv, -1);
                    if (g_p2n.engineOn)
                        VEHICLE::SET_VEHICLE_ENGINE_ON(nv, true, true,
                                                       false);
                    if (g_p2n.setSiren) VEHICLE::SET_VEHICLE_SIREN(nv, true);
                    if (g_p2n.muteSirens)
                        VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(nv, true);
                    t.veh = nv;
                    t.spawnOk = true;
                    t.deadline = now + kFtAttachMs;
                    t.phase = kFtAttach;
                } else {
                    const char* name = kFleetTestOrder[t.idx];
                    FleetAppendLine(name, DlsSettingIdForModel(name),
                                    anyClear ? "CREATEFAIL" : "NOROOM",
                                    "-", -1, "-", "-", "-", "-",
                                    "FAIL");
                    FleetNoteFailed(name);
                    FleetNext();
                }
            } else if (now > t.deadline) {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(t.wantModel);
                if (t.idx == kFleetCensusIdx) {
                    t.report.Add("riot2 spawn=LOADFAIL EXPECTED (DLC "
                                 "not loaded)\n");
                    FtCopy(t.census, int32_t(sizeof(t.census)),
                           "LOADFAIL EXPECTED (DLC not loaded)");
                    FleetWriteReport();
                    FleetBeginEnd();
                } else {
                    const char* name = kFleetTestOrder[t.idx];
                    FleetAppendLine(name, DlsSettingIdForModel(name),
                                    "LOADFAIL", "-", -1, "-", "-", "-",
                                    "-", "FAIL");
                    FleetNoteFailed(name);
                    FleetNext();
                }
            }
            break;
        }
        case kFtAttach: {
            if (g_dls.veh == t.veh && g_dls.cfg) {
                t.walkCfg = g_dls.cfg;
                t.source = g_dls.source;
                t.settingId = g_dls.settingId;
                if (t.settingId > 0) {
                    const uint64_t block = DlsMemBlockFor(t.settingId);
                    uint8_t hdr[4] = {0, 0, 0, 0};
                    if (block &&
                        DmReadBytes(block + kDmRateOff, 4, hdr))
                        t.rate = int32_t(DmBufU32(hdr, 0));
                }
                t.baseApplies = g_dlsMem.applies;
                t.baseRestores = g_dlsMem.restores;
                t.baseVfail = g_dlsMem.verifyFails;
                FleetEnterStage(1);
            } else if (now > t.deadline) {
                // The machinery never attached (no config resolves
                // for the model): no walk is possible.
                const char* name = kFleetTestOrder[t.idx];
                FleetAppendLine(name, DlsSettingIdForModel(name), "OK",
                                "none", -1, "SKIP", "SKIP", "SKIP", "-",
                                "FAIL");
                FleetNoteFailed(name);
                FleetRetireCurrent();
                FleetNext();
            }
            break;
        }
        case kFtStage:
            if (now >= t.deadline) FleetEvalStage();
            break;
        case kFtStage0:
            if (now >= t.deadline) FleetFinishModel();
            break;
        case kFtEndSettle:
            if (now >= t.deadline) {
                FleetRetireCurrent();
                t.wantModel = FleetModelHash("police");
                STREAMING::REQUEST_MODEL(t.wantModel);
                t.endRetries = 0;
                t.deadline = now + kFtLoadMs;
                t.phase = kFtEndLoad;
            }
            break;
        case kFtEndLoad: {
            if (STREAMING::HAS_MODEL_LOADED(t.wantModel)) {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(t.wantModel);
                Ped ped = 0;
                Vehicle nv = 0;
                const bool ready = PlayerReady(ped);
                if (ready) nv = FleetSpawnClear(ped, t.wantModel,
                                                 anyClear);
                if (!nv && ready) {
                    // Degenerate fallback: the ring found no room —
                    // force the Stanier in ahead of the player rather
                    // than leave him car-less at the end of the test.
                    const Vector3 pp =
                        ENTITY::GET_ENTITY_COORDS(ped, true);
                    const Vector3 fw =
                        ENTITY::GET_ENTITY_FORWARD_VECTOR(ped);
                    nv = VEHICLE::CREATE_VEHICLE(
                        t.wantModel,
                        MakeVec(pp.x + fw.x * 8.0f, pp.y + fw.y * 8.0f,
                                pp.z),
                        ENTITY::GET_ENTITY_HEADING(ped), false, false,
                        false);
                    if (nv && g_p2n.groundVeh)
                        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(nv,
                                                                5.0f);
                    if (nv && g_p2n.mission)
                        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(nv, true,
                                                             true);
                }
                if (nv) {
                    if (g_p2n.warpPed)
                        PED::SET_PED_INTO_VEHICLE(ped, nv, -1);
                    if (g_p2n.engineOn)
                        VEHICLE::SET_VEHICLE_ENGINE_ON(nv, true, true,
                                                       false);
                }
                FleetFinalize();
            } else if (now > t.deadline) {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(t.wantModel);
                if (++t.endRetries < 2) {
                    STREAMING::REQUEST_MODEL(t.wantModel);
                    t.deadline = now + kFtLoadMs;
                } else {
                    // The Stanier would not stream back in — it is
                    // his save's own spawn car, so this is a
                    // can't-happen path in practice; the report
                    // still finalizes honestly.
                    FleetFinalize();
                }
            }
            break;
        }
        default: break;
    }
}
