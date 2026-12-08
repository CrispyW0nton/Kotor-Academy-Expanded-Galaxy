#pragma once
#include <cstdint>

namespace companionkit181 {
enum class Role : uint8_t { None, Canderous, Mandalore };
constexpr uint32_t Invalid = 0x7f000000u;
constexpr uint32_t PeerPermit = 0x0800u;
constexpr unsigned Marker = 0x40u;
constexpr const char* marker(Role r) {
    return r == Role::Canderous ? "KJA_CAND_KIT" : r == Role::Mandalore ? "KJA_MAND_KIT" : "";
}
constexpr unsigned roster(Role r) {
    return r == Role::Canderous ? 1u : r == Role::Mandalore ? 2u : 12u;
}
constexpr Role role(unsigned campaign) {
    return campaign == 3 ? Role::Canderous : campaign == 2 ? Role::Mandalore : Role::None;
}
constexpr const char* FlameItem = "ck181_flame";
constexpr const char* RocketItem = "ck181_rocket";
struct Device {
    unsigned selector, slot;
    const char* item;
};
constexpr Device devices[] = {{3, 7, FlameItem}, {5, 8, RocketItem}, {1, 10, "kja_bhjet"}};
constexpr unsigned count(Role r) {
    return r == Role::Mandalore ? 3u : r == Role::Canderous ? 2u : 0u;
}
constexpr unsigned offered(unsigned index) {
    return 1u << index;
}
constexpr unsigned equipped(unsigned index) {
    return 1u << (index + 3u);
}
constexpr bool should_create(unsigned state, unsigned index, bool possessed) {
    return (state & offered(index)) == 0 && !possessed;
}
constexpr unsigned finished(Role r) {
    const unsigned mask = (1u << count(r)) - 1u;
    return Marker | mask | (mask << 3);
}
constexpr bool valid_marker(Role r, unsigned value) {
    return r != Role::None && (!value || ((value & Marker) && !(value & ~finished(r))));
}
constexpr bool member(Role r, unsigned count, const int32_t (&members)[3], int32_t controlled) {
    if (r == Role::None || count > 3) return false;
    const auto idx = int32_t(roster(r));
    if (controlled == idx) return true;
    for (unsigned i = 0; i < count; ++i)
        if (members[i] == idx) return true;
    return false;
}
constexpr bool ai(Role r, uint32_t actor, uint32_t player, bool ordinary_member, bool usable) {
    return r != Role::None && actor && actor != Invalid && actor != player && ordinary_member && usable;
}
constexpr bool enemy_target(uint32_t actor, uint32_t player, uint32_t other, bool party, bool hostile) {
    return other && other != Invalid && other != actor && other != player && !party && hostile;
}
}
