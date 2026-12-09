#pragma once
#include <algorithm>
#include <cstdint>

namespace walker_balance {
constexpr float opening_s = 4.5f;
constexpr float first_salvo_s = 24.f;
constexpr float first_stomp_s = 8.f;
constexpr float recovery_s = 3.f;
constexpr int companion_splash_max = 6;
constexpr bool recover_after_projectiles(int bolts, int rockets, bool in_flight) {
    return !bolts && !rockets && !in_flight;
}

enum class Family { ordinary, wrist, ion, antidroid, heavy };

constexpr Family weapon_family(uint32_t base_item) {
    switch (base_item) {
        case 15:
        case 18: return Family::ion;
        case 13:
        case 23:
        case 24: return Family::heavy;
        default: return Family::ordinary;
    }
}
constexpr Family effect_family(uint32_t spell, bool wrist, Family classic_weapon) {
    if (spell == 0xffffffffu) return wrist ? Family::wrist : classic_weapon;
    return spell == 12 || spell == 13 || spell == 47 ? Family::antidroid : Family::ordinary;
}
inline const char* name(Family family) {
    switch (family) {
        case Family::wrist: return "wrist";
        case Family::ion: return "ion_weapon";
        case Family::antidroid: return "antidroid_force";
        case Family::heavy: return "heavy_weapon";
        default: return "ordinary";
    }
}
constexpr float multiplier(Family family, float wrist) {
    switch (family) {
        case Family::wrist: return wrist;
        case Family::ion: return 2.5f;
        case Family::antidroid: return 3.f;
        case Family::heavy: return 2.f;
        default: return 1.f;
    }
}

template <class T> constexpr void scale_channels(T* channels, float scale) {
    for (int i = 0; i < 15; ++i) {
        if (channels[i] > 0 && channels[i] < 30000)
            channels[i] = T(std::min(30000, int(float(channels[i]) * scale + .5f)));
    }
}

struct Walker {
    uint32_t id = 0, area = 0;
    uintptr_t body = 0;
    constexpr bool matches(uint32_t target, uint32_t area_id, uintptr_t object) const {
        return id && target == id && area_id == area && object == body;
    }
};
inline Walker walker;
inline void (*weapon_log)(Family, uint32_t, uint32_t, int, int, float) = nullptr;

struct Delivery {
    uint64_t effect = 0;
    uint32_t creator = 0;
    Walker target{};
    Family family = Family::ordinary;
    uint64_t due = 0;
    constexpr bool matches(uint64_t key, uint32_t source, const Walker& current) const {
        return effect && effect == key && creator == source && target.matches(current.id, current.area, current.body);
    }
};
inline Delivery wrist_delivery;
struct ClassicDeliveries {
    Delivery pending[16]{};

    constexpr void clear() {
        for (auto& hit : pending) hit = {};
    }
    constexpr void remember(Delivery hit, uint64_t now) {
        for (const auto& entry : pending)
            if (entry.effect == hit.effect && entry.due >= now) return;
        for (auto& entry : pending) {
            if (!entry.effect || now > entry.due) {
                entry = hit;
                return;
            }
        }
    }
    constexpr Family take(uint64_t effect, uint32_t creator, const Walker& current, uint64_t now) {
        for (auto& entry : pending) {
            if (!entry.matches(effect, creator, current)) continue;
            const auto family = now <= entry.due ? entry.family : Family::ordinary;
            entry = {};
            return family;
        }
        return Family::ordinary;
    }
};
inline ClassicDeliveries classic_deliveries;
} // namespace walker_balance
