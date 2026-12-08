#pragma once
#include <cmath>
#include <cstring>
#include <cstdint>

namespace kja_cloth_kit03c {
inline bool enabled = false; // Existing kit03c_preserve_cloth gate, unchanged.
inline bool cloth13r = true;
using Logger = void (*)(const char*, ...);
inline Logger logger = nullptr;

// PFBNM's existing nine quaternion writers, in their original order.
inline constexpr const char* pfbnm_writers[] = {"fRobe1_g", "rSleeve1_g", "lSleeve1_g", "mRobe1_g", "mRobe2_g",
                                                "rRobe1_g", "rRobe2_g",   "lRobe1_g",   "lRobe2_g"};
// Jal Shey bodies have three three-node skirt chains, no sleeve/front chain. The third node is the endpoint particle,
// not a quaternion writer.
inline constexpr const char* jal_shey_writers[] = {"mRobe1_g", "mRobe2_g", "rRobe1_g",
                                                   "rRobe2_g", "lRobe1_g", "lRobe2_g"};
struct Profile {
    const char* model;
    const char* const* bones;
    unsigned count;
    bool legacy;
};
inline constexpr Profile profiles[] = {
    {"PFBNM", pfbnm_writers, 9, true},           {"PFBMM", jal_shey_writers, 6, false},
    {"PMBMM", jal_shey_writers, 6, false},       {"krdfh_pfbmm", jal_shey_writers, 6, false},
    {"krdmh_pmbmm", jal_shey_writers, 6, false}, {"ktrfh_pfbmm", jal_shey_writers, 6, false},
    {"ktrmh_pmbmm", jal_shey_writers, 6, false}};
inline const Profile* profile_for(const char* model) {
    if (model)
        for (const auto& p : profiles)
            if (!_stricmp(model, p.model)) return &p;
    return nullptr;
}
inline bool matches(const Profile* p, const char* bone) {
    if (p && bone)
        for (unsigned i = 0; i < p->count; ++i)
            if (!_stricmp(bone, p->bones[i])) return true;
    return false;
}
inline bool owns(const char* model, const char* bone, bool loaded) {
    if (!enabled || !loaded || !model || !bone) return false;
    const auto* p = profile_for(model);
    return p && (p->legacy || cloth13r) && matches(p, bone);
}
inline bool preserve(const char* model, const char* bone, bool loaded, const float* current, float* next) {
    if (!owns(model, bone, loaded)) return false;
    double norm = 0;
    for (int i = 0; i < 4; ++i) {
        if (!std::isfinite(current[i])) return false;
        norm += double(current[i]) * current[i];
    }
    if (std::abs(norm - 1.0) > .02) return false;
    std::memcpy(next, current, 4 * sizeof(float));
    return true;
}
// Per bound Cache stamp: no actor-alternation spam, no log on failed writes. This proves native rotations survived a
// committed JA pose; it does NOT claim ClothDynamicsK2 simulated these models (its snapshot is PFBNM-only).
inline void committed(const char* model, uint32_t& prior, bool loaded, unsigned matched, unsigned kept) {
    const auto* p = profile_for(model);
    if (!p || p->legacy || !logger) return;
    const uint32_t stamp =
        uint32_t(enabled) | (uint32_t(cloth13r) << 1) | (uint32_t(loaded) << 2) | (matched << 8) | (kept << 16);
    if (stamp == prior) return;
    prior = stamp;
    const char* path = !cloth13r             ? "switch_off"
                       : !enabled            ? "kit03c_off"
                       : !loaded             ? "module_missing"
                       : matched != p->count ? "missing_writers"
                       : kept != p->count    ? "invalid_native_quaternion"
                                             : "native_preserved";
    logger(
        "CLOTH13R owner model=%s switch=%d kit03c=%d module=%d matched=%u kept=%u expected=%u path=%s source=native_local solver_coverage=unverified",
        model, int(cloth13r), int(enabled), int(loaded), matched, kept, p->count, path);
}
}
