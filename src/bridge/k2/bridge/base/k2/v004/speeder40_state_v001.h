#pragma once
#include <cstdint>
// Identity and hit permits of the 302NAR Serroco speeder boss, shared by ENEMY01 (no JA grant), the ragdoll layer (no
// ragdoll on its pilot), the thrown-saber and wrist-rocket impact paths, and the speeder runtime (JR01).
namespace kja_speeder40_state {
inline uint32_t id = 0; // the live speeder creature in the current area (0 = none)
inline float pos[3]{};
inline bool have_pos = false; // Where the speeder is drawn (its JA hitbox follows it)
inline uint32_t allow_target = 0,
                allow_until = 0; // a thrown saber / wrist rocket is applying damage to this target (GetTickCount ms)
inline bool cine_on = false;
inline float cine
    [7]{}; // SPEEDER41 scene camera: eye xyz, look-at xyz (K2 world metres), vertical FOV degrees (0 = leave), read by the render hook
inline void (*tick)(const void* combat_snapshot) =
    nullptr; // called by ENEMY01 every frame on the game thread (const kja_cb_k2*)
inline void allow(uint32_t target, uint32_t now_ms) {
    allow_target = target;
    allow_until = now_ms + 80u;
}
inline bool tagged(const char* tag) {
    const char* s = "kja_srspd_pilot";
    if (!tag) return false;
    for (; *s; ++s, ++tag) {
        char c = *tag;
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        if (c != *s) return false;
    }
    return *tag == 0;
}
}
