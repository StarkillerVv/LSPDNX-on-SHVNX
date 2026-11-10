#pragma once
// Host-suite shim for the ScriptHookV-NX SDK's script.h/types.h.
// The real SDK typedefs the entity handles as int32_t-based types
// (see src/core_types.h's header note: "they come from the SDK
// header itself"). Only the names the compiled units actually use
// are provided, with the same underlying types.
#include <cstdint>

using Ped = int32_t;
using Vehicle = int32_t;
using Entity = int32_t;
using Hash = uint32_t;
using Player = int32_t;
using Object = int32_t;
using Interior = int32_t;

struct Vector3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

// The one SDK native wrapper src/dls.cpp calls directly (the
// vehicle display-name lookup behind the name cache). No game on
// the host: it reads as no name, which no battery depends on.
namespace VEHICLE {
inline const char* GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(uint32_t) {
    return nullptr;
}
} // namespace VEHICLE
