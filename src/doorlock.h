#pragma once
// DoorLock declarations (extracted from core.h, LSPDNX Phase 2
// step 4): the door log ring, the tick + geometry helpers and
// the catalog self-test hook. The door catalog data itself
// lives in door_models.h (single-definition inline tables).
// Definitions: doorlock.cpp + core.cpp (log ring storage).

constexpr int32_t kDoorLogEntries = 6;
constexpr int32_t kDoorLogLineCap = 192;
constexpr int32_t kDoorProbeOptions = 7;   // SCRIPT_SHAPETEST_OPTION_DEFAULT

void NotifyDoor(const char* text);
// DoorLock geometry helpers (defined in doorlock.cpp)
void DoorLockTick();
float DoorSin(float rad);
float DoorCos(float rad);

extern char g_doorLog[kDoorLogEntries][kDoorLogLineCap];
extern int32_t g_doorLogHead;
extern int32_t g_doorLogCount;

bool DoorLockCatalogSelfTest();
// 2026-10-30 fix seams (pure; defined in doorlock.cpp): the D-1
// engine-cell quantization, the §1.4 fan acceptance test, and the
// D-5 split predicate over record geometry.
bool DoorLockCellSelfTest();
bool DoorFanAcceptSelfTest();
bool DoorSplitDetectSelfTest();
float DoorSqrt(float v);
