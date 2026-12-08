#pragma once
#include <cstdint>

namespace kja_hk47kit01 {

enum class Ability { none, flame, rocket };

constexpr Ability ability(unsigned spell) {
    return spell == 120 ? Ability::flame : spell == 190 ? Ability::rocket : Ability::none;
}

constexpr const char* name(Ability tool) {
    return tool == Ability::flame ? "flame" : tool == Ability::rocket ? "rocket" : "none";
}

constexpr unsigned utility_base = 76;

constexpr unsigned utility_slot(uintptr_t item, uintptr_t left, uintptr_t right) {
    if (!item) return 0;
    return left == item ? 0x80 : right == item ? 0x100 : 0;
}

constexpr bool permits(Ability tool, unsigned slot, unsigned base, bool active, bool usable, bool script_matches,
                       bool rocket_item) {
    return tool != Ability::none && (slot == 0x80 || slot == 0x100) && base == utility_base && active && usable &&
           script_matches && (tool != Ability::rocket || rocket_item);
}

constexpr bool flame_range(float metres) {
    return metres >= 1.0f && metres <= 4.0f;
}

inline bool flame_corridor(float dx, float dy, float dz, float x, float y, float z) {
    const float d = dx * dx + dy * dy + dz * dz;
    if (!(d >= 1.f && d <= 16.f)) return false;
    const float u = (x * dx + y * dy + z * dz) / d;
    const float t = u < 0.f ? 0.f : u > 1.f ? 1.f : u;
    const float a = x - t * dx, b = y - t * dy, c = z - t * dz;
    return a * a + b * b + c * c > 2.25f;
}

constexpr const char* appearance_label(unsigned row) {
    switch (row) {
        case 3: return "Party_NPC_HK47";
        case 690: return "Party_NPC_HK47_Repair01";
        case 691: return "Party_NPC_HK47_Repair02";
        case 692: return "Party_NPC_HK47_Repair03";
        case 693: return "Party_NPC_HK47_Repair04";
        case 694: return "Party_NPC_HK47_Repair05";
        default: return nullptr;
    }
}

constexpr bool flame_tell(bool named, bool party, unsigned spell) {
    return (named || party) && ability(spell) == Ability::flame;
}

// Only a finite native property with exactly one use consumed certifies payment.
constexpr bool paid(unsigned before, unsigned after) {
    return before && after + 1u == before;
}

struct Grant {
    uint32_t actor = 0, generation = 0, host = 0, area = 0, item = 0, property = 0;
    uintptr_t identity = 0;
    Ability tool = Ability::none;

    bool same(const Grant& next) const {
        return actor == next.actor && host == next.host && area == next.area && item == next.item &&
               property == next.property && identity == next.identity && tool == next.tool &&
               (!generation || !next.generation || generation == next.generation);
    }

    unsigned update(Grant next) {
        if (same(next)) {
            if (next.generation) generation = next.generation;
            return 0;
        }
        const unsigned events = (identity ? 1u : 0u) | (next.identity ? 2u : 0u);
        *this = next;
        return events; // withdraw then grant if both are present
    }
};

} // namespace kja_hk47kit01
