// Original MDRAG13S1 policy. Presentation never changes HP, rolls, damage or death.
#pragma once
#include <cstdint>
#include <memory>
namespace rag01_visible {
struct Skin;
}
namespace kja_mesh_contact {
struct Surface;
}
namespace kja_mdrag13s1 {
inline bool world = false, dismember = false;
inline bool rag01_enabled = false;
inline bool (*protect_huyang)(uint32_t) = nullptr;
// Stack-owned reservation. It has no authority after the releasing call returns.
struct ThrowRelease {
    uint32_t host = 0, area = 0, session = 0, target = 0, generation = 0, owner = 0, revision = 0, frame = 0;
    uint64_t qpc = 0, effect = 0;
    kja_vec3 feet{}, metresPerSecond{};
    // Optional post-release presentation handoff. Only populated while a real F hold is proved.
    uint32_t caster = 0, press = 0, groupSlot = 0;
    uint64_t holdUntilMs = 0;
    float rangeMetres = 0;
    bool held = false, massGrip = false;
    kja_vec3 gripPoint{};
    std::shared_ptr<rag01_visible::Skin> skin;
};
inline bool (*rag01_prepare_throw)(ThrowRelease&) = nullptr;
inline void (*rag01_finish_death)(uint32_t, uint32_t, const ThrowRelease&) = nullptr;
inline bool (*rag01_grip_pose)(uint32_t) = nullptr;
inline void (*rag01_request_skin)(const kja_cb_k2&, uint32_t, uint32_t) = nullptr;
inline void (*rag01_death)(uint32_t target, uint32_t generation) = [](uint32_t target, uint32_t generation) {};
// Presentation only, following combat's matched native lethal observation.
struct DroidPartsHit53 {
    int hp_before = 0, damage = 0;
    const kja_mesh_contact::Surface* surface = nullptr;
    bool alive = false, explosion = false, parts_only = false;
};
inline bool (*droidrag53_hit)(uint32_t, const kja_cb_k2&, const kja_cb_event&, bool, const DroidPartsHit53&) = nullptr;
inline bool (*droidparts53_disarmed)(const kja_cb_k2&, uint32_t, unsigned) = nullptr;
inline bool (*death)(int, uint32_t, uint32_t) = nullptr;
struct NativeVictim {
    uint32_t epoch = 0, area = 0, target = 0, generation = 0;
    uintptr_t server = 0, client = 0, gob = 0, model = 0, root = 0;
    constexpr bool valid() const {
        return epoch && area && target && generation && server && client && gob && model && root;
    }
};
constexpr bool same_victim(const NativeVictim& a, const NativeVictim& b) {
    return a.valid() && b.valid() && a.epoch == b.epoch && a.area == b.area && a.target == b.target &&
           a.generation == b.generation && a.server == b.server && a.client == b.client && a.gob == b.gob &&
           a.model == b.model && a.root == b.root;
}
inline NativeVictim (*unowned_victim)(const kja_cb_k2&, const kja_cb_event&, bool) = nullptr;
inline void (*unowned_death)(const NativeVictim&) = nullptr;
inline bool (*sharp)(const kja_cb_event&) = nullptr;
inline void (*pose_source)(uintptr_t) = nullptr;
inline uint32_t published = 0, declined = 0;
inline bool slashing(uint32_t cls, uint32_t flags) {
    return (cls == KJA_W_MELEE || cls == KJA_W_MELEE_STAFF) && (flags & 4u) != 0;
}
}
