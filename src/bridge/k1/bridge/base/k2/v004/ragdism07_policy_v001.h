#pragma once
#include <cmath>
#include <cstdint>
#include <string_view>

namespace kja_ragdism07 {
enum Family : unsigned { unknown = 0, humanoid = 1, modular = 2, droid = 4, creature = 8 };
inline constexpr unsigned familyMask = humanoid | modular | droid | creature;
inline constexpr unsigned jointCandidates = 10;
inline constexpr unsigned pieces = 16;
inline constexpr double lootRadius = .35;
inline constexpr double solverWorkMs = 1.5;
inline unsigned ragdollFamilies = 0, dismemberFamilies = 0;
inline bool live = false, legacyProfiles = true;

inline constexpr Family family(std::string_view model) {
    if (model == "n_sithcommando") return humanoid;
    if (model == "n_sithcomf") return modular;
    if (model == "p_hk47") return droid;
    if (model == "c_kinrath") return creature;
    return unknown;
}
inline constexpr const char* name(Family value) {
    switch (value) {
        case humanoid: return "humanoid";
        case modular: return "modular_humanoid";
        case droid: return "droid";
        case creature: return "creature";
        default: return "unknown";
    }
}
inline constexpr char fold(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c;
}
inline constexpr bool starts(std::string_view value, std::string_view prefix) {
    if (value.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i)
        if (fold(value[i]) != prefix[i]) return false;
    return true;
}
inline constexpr bool huyang(std::string_view identity) {
    return starts(identity, "p_huyang") || starts(identity, "huyang");
}
inline constexpr bool protected_identity(std::string_view identity) {
    return huyang(identity) || starts(identity, "malak") || starts(identity, "n_darthmalak") ||
           starts(identity, "npc_v_malak") || starts(identity, "n_malak") || starts(identity, "sion") ||
           starts(identity, "darthsion") || starts(identity, "n_darthsion") || starts(identity, "nihilus") ||
           starts(identity, "darthnihilus") || starts(identity, "n_darthnihilus") || starts(identity, "traya") ||
           starts(identity, "darthtraya") || starts(identity, "n_darthtraya") || starts(identity, "atris") ||
           starts(identity, "p_atris") || starts(identity, "n_atris") || starts(identity, "kreia") ||
           starts(identity, "p_kreia") || starts(identity, "n_kreia") ||
           starts(identity, "c_turret"); // Turrets play their native death (no ragdoll / dismemberment)
}
inline constexpr bool enabled(unsigned mask, Family value) {
    return mask <= familyMask && (mask & value) != 0;
}
// With legacy disabled, an unmasked model stays on the exact route and is refused.
inline constexpr bool exact_route(bool legacy, unsigned mask, Family value) {
    return !legacy || enabled(mask, value);
}
inline constexpr bool protected_target(std::string_view tag, std::string_view model, bool party = false,
                                       bool plot = false, bool min1hp = false) {
    return party || plot || min1hp || protected_identity(tag) || protected_identity(model);
}
inline constexpr const char* route_refusal(bool exact, unsigned mask, Family value, bool rig, bool saber) {
    if (!exact) return nullptr;
    if (!enabled(mask, value)) return "ragdism07_family_disabled";
    if (!rig || !saber) return "ragdism07_saber_and_rig_required";
    return nullptr;
}
inline constexpr bool stepping(uint64_t start, uint64_t now, uint64_t frequency) {
    return frequency && now >= start && 1000. * double(now - start) < solverWorkMs * double(frequency);
}
template <class V> inline void clamp_xy(V& point, V anchor, double radius = lootRadius) {
    const double x = point.x - anchor.x, y = point.y - anchor.y;
    const double distance = std::hypot(x, y);
    if (distance > radius) {
        point.x = anchor.x + x * (radius / distance);
        point.y = anchor.y + y * (radius / distance);
    }
}
struct CutKey {
    uint32_t session = 0, host = 0, area = 0, victim = 0, generation = 0, attacker = 0, hit = 0;
    uint64_t qpc = 0;
    constexpr bool operator==(const CutKey& a) const {
        return session == a.session && host == a.host && area == a.area && victim == a.victim &&
               generation == a.generation && attacker == a.attacker && hit == a.hit && qpc == a.qpc;
    }
};
}
