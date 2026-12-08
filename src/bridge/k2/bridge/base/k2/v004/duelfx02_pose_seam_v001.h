#pragma once
#include <cstdint>
namespace kja_duelfx02_pose {
inline void (*animated)(uintptr_t, uint32_t) = nullptr;
inline bool (*transform)(uint32_t, kja_vec3&, float&) = nullptr;
inline float (*weight)(uintptr_t, uint32_t) = nullptr;
inline bool (*presenting)(uint32_t) = nullptr;
inline void (*applied)(uintptr_t, uint32_t, float) = nullptr;
// duelsync13o_ground=1 shows the native exchange clip's own rootdummy HEIGHT (its crouch, authored with its legs)
// instead of the JA solve's; ground13o(body, ja_z, clip_z, weight) reports both heights to the receiver (one log line
// per side per exchange).
inline bool ground13o_on = true;
inline void (*ground13o)(uintptr_t, float, float, float) = nullptr;
}
