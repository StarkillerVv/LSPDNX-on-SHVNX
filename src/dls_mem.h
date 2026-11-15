#pragma once
// DLS MEMORY BACKEND - PRIVATE declarations (extracted from
// core.h, LSPDNX Phase 2 step 7). The carcols memory layout
// constants (kDm*), the backend state type, its extern and
// the DlsMem* backend API. Consumers outside the DLS backend
// use the public interface in dls.h; this header exists so
// the backend surface has exactly one declaration home.
// Definitions: dls_mem.cpp + core.cpp (state storage).
#include "dls.h"

constexpr uint64_t kDmRateOff = 0x2C;            // rate word in the
constexpr uint64_t kDmSettingBlockSize = 0x5E8;  // 21 records x 0x48
constexpr uint64_t kDmPhaseOff = 0x14;           // phase in a record —
constexpr uint64_t kDmF18Off = 0x18;             // the steady recipe
constexpr uint64_t kDmColorOff = 0x38;           // color in a record

struct DlsMemState {
    int32_t phase = 0;  // 0 walk (base + collect, merged), 2 scan,
                        // 3 done (phase 1 retired with the merge)
    // the merged walk: one cursor drives both the base search
    // (sliced FindMainBase logic) and the region collect (sliced
    // CollectRegions logic); baseIndex counts walk steps (it is
    // the index recorded on base candidates).
    uint64_t baseCursor = 0;  // retired (kept for state shape)
    uint32_t baseIndex = 0;
    bool baseDone = false;
    uint64_t mainBase = 0;
    uint64_t foundBase = 0;
    uint64_t quorumBase = 0;
    uint32_t quorumMask = 0;
    uint64_t bestBase = 0;
    int32_t bestHits = 0;
    // region collect (sliced CollectRegions)
    uint64_t collectCursor = 0;
    bool collectOverflow = false;
    // scan execution (sliced ExecuteScan)
    int32_t scanIdx = 0;
    uint64_t scanPos = 0;
    bool regionOpen = false;
    int32_t regionsDone = 0;
    int32_t regionsScanned = 0;
    int32_t chunksAbandoned = 0;
    uint64_t bytesScanned = 0;
    bool finished = false;
    bool found = false;
    int32_t anchorId = 0;
    uint64_t anchorBlock = 0;
    // locate diagnostics (§7): time-to-found on the game timer,
    // whether the early-exit path took it, and how many
    // candidates failed the inline full-table proof on the way.
    int32_t locateStartMs = -1;
    int32_t scanMs = -1;
    bool scanEarly = false;
    int32_t scanRejects = 0;
    // own-image exclusion span (ComputeOwnAnchors)
    uint64_t ownSpanLo = 0, ownSpanHi = 0;
    // applied state: the one player-active written id
    bool apActive = false, apWritten = false, apDefault = false;
    int32_t apId = 0, apStage = kDlsStageDefault;
    uint64_t apBlock = 0;
    const DlsCfg* apCfg = nullptr;
    // failed-apply latch: this (id, stage, cfg) is known-bad until
    // the desire changes (verify failure or write fault)
    bool failLatched = false;
    int32_t failId = 0, failStage = 0;
    const DlsCfg* failCfg = nullptr;
    // diagnostics (self-test rows; diagDirty asks Run() to rewrite
    // lspdnx-selftest.txt with the new values)
    int32_t applies = 0, restores = 0, verifyFails = 0;
    bool restoreFailed = false;
    bool diagDirty = false;
};

extern DlsMemState g_dlsMem;

int32_t DlsMemActiveRate();
void DlsMemTick();
void ReplayPromptSuppress();
uint64_t DlsMemBlockFor(int32_t id);
void DlsMemSync(bool active, const DlsCfg* cfg, int32_t stage, int32_t settingId);
