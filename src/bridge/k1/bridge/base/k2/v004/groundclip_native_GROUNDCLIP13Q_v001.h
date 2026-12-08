//  GPL-2.0-only. Include after enemy_native_ENEMY01_v002.h. NPCs only, game thread only.
#pragma once
namespace kja_groundclip13q {
inline bool enabled = true;
// Optional owned-creature support, evaluated before the generic up-only clamp.
inline bool (*creature_support)(uint32_t, kja_vec3&) = nullptr;
inline void (*logger)(const char*, ...) = nullptr;
// Bounded change-only diagnostic, independently keyed per writer and object.
struct Seen {
    uint32_t id = 0;
    const char* cause = nullptr;
    float dz = 0;
};
inline Seen seen[64]{};
inline unsigned cursor = 0;
inline void configure(const wchar_t* ini, void (*log)(const char*, ...)) {
    enabled = GetPrivateProfileIntW(L"kja", L"groundclip13q", 1, ini) != 0;
    logger = log;
    for (auto& s : seen) s = {};
    cursor = 0;
    if (logger)
        logger("GROUNDCLIP13Q bridge config enabled=%d floor=K2_walkmesh direction=up_only authored_root=unchanged",
               int(enabled));
}
inline bool clamp(uint32_t id, kja_vec3& feet, const char* cause) {
    if (!enabled || !id || !kja_cb::finite(feet)) return false;
    if (creature_support && creature_support(id, feet)) return true;
    float z = 0;
    if (!kja_enemy_native::walk_height(id, feet, z) || !std::isfinite(z) || feet.z >= z) return false;
    const float dz = z - feet.z;
    // A correction, never a lift. More than a metre means the walkmesh found here belongs to another level (a cliff top
    // over the body).
    if (dz > 1.f) {
        static unsigned refused = 0;
        if (logger && refused++ < 24)
            logger("GROUND357 refused id=%08x cause=%s dz_m=%.3f floor_m=%.3f feet=(%.2f,%.2f,%.2f)", id, cause,
                   double(dz), double(z), double(feet.x), double(feet.y), double(feet.z));
        return false;
    }
    feet.z = z;
    Seen* entry = nullptr;
    for (auto& s : seen)
        if (s.id == id && s.cause == cause) {
            entry = &s;
            break;
        }
    const bool changed = !entry || std::fabs(entry->dz - dz) > .001f;
    if (!entry) entry = &seen[cursor++ % 64];
    *entry = {id, cause, dz};
    if (changed && logger)
        logger("GROUNDCLIP13Q clamp id=%08x cause=%s dz_m=%.6f floor_m=%.6f", id, cause, double(dz), double(z));
    return true;
}
}
