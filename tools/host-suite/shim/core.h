#pragma once
// Host-suite shim for src/core.h. The tree's src/dls.cpp (copied
// fresh into the build dir by run.sh, so its quoted #include
// "core.h" lands here) only needs from the real core.h: the
// foundation types (StrBuf & friends, via the tree's own
// core_types.h on the shim script.h), the XmlStrEq forward
// declaration (the real core.h carries it; dls.h relies on it),
// and the two SHVNX file/native-availability entry points, which
// main.cpp stubs (no SD card on the host: every file read misses,
// so DlsResolve always lands on the embedded defaults — the same
// code path the boot test exercises for its sheriff check).
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "script.h"
#include "core_types.h"

bool XmlStrEq(const char* a, const char* b);

// Core.h constants + helpers the compiled units use, carried
// verbatim from src/core.h (values are the shipped ones).
constexpr int32_t kDlsStageDefault = 3;
constexpr int kSigLights = 20;
inline uint32_t FloatBits(float f) {
    uint32_t u = 0;
    __builtin_memcpy(&u, &f, sizeof(u));
    return u;
}

// Defined in src/dls.cpp; src/dls_mem.cpp sees it through the
// real core.h, the extracted functions see it through here.
const char* VehicleModelKey(uint32_t hash);

bool nativeIsAvailable(uint64_t hash);
bool scriptReadFile(const char* relativePath, void* buffer,
                    size_t maxBytes, size_t* bytesRead);

// Minimal ScriptHook invoker stand-in: dls.cpp's vehicle-name
// cache probes two text natives through it. On the host there is
// no game, so every invoke returns the type's zero value (the
// display-name native reads as null, exactly the stub the 2026-11-07
// parser harness used; the name cache then reports no name, which
// no battery depends on).
namespace ScriptHook {
template <typename R, typename... A>
R invoke(uint64_t, A...) {
    return R{};
}
} // namespace ScriptHook
