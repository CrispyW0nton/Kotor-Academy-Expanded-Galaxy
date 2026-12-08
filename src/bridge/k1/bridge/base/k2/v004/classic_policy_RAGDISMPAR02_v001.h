// Original KJA presentation policy. All addresses below are for the admitted swkotor2 host.
#pragma once
#include <cstdint>
namespace ragpar {
enum class Source : unsigned { unknown, melee_record, ranged_record, melee_damage, ranged_damage };
constexpr Source source(uintptr_t return_address) {
    switch (return_address) {
        case 0x006e071f: return Source::melee_record;
        case 0x006ddc16: return Source::ranged_record;
        case 0x006e08a3: return Source::melee_damage;
        case 0x006de070: return Source::ranged_damage;
        default: return Source::unknown;
    }
}
constexpr bool pair(Source record, Source damage) {
    return (record == Source::melee_record && damage == Source::melee_damage) ||
           (record == Source::ranged_record && damage == Source::ranged_damage);
}
struct Body {
    uint32_t epoch{}, area{}, player{}, target{};
    uintptr_t server{}, client{}, gob{}, model{}, root{};
};
constexpr bool same_body(const Body& a, const Body& b) {
    return a.epoch && a.server && a.client && a.gob && a.model && a.root && a.epoch == b.epoch && a.area == b.area &&
           a.player == b.player && a.target == b.target && a.server == b.server && a.client == b.client &&
           a.gob == b.gob && a.model == b.model && a.root == b.root;
}
constexpr bool lethal(int before, int after, uint32_t player, uint32_t damager, bool exclusive) {
    return exclusive && before > 0 && after <= 0 && player == damager;
}
constexpr bool recent(uint64_t older, uint64_t newer, uint64_t frequency, unsigned divisions) {
    return older && frequency && divisions && newer >= older && newer - older <= frequency / divisions;
}
}
