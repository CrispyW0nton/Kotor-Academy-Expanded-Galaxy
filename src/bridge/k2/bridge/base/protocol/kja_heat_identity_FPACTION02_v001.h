#pragma once
#include "kja_heat_HEAT01_v001.h"
namespace kja_heat_identity {
// Compatible optional extension: v1 mapping/record sizes are unchanged. Older readers ignore these reserved words;
// older writers clear them and fail this presentation admission. This does not change heat tuning or fire authority.
constexpr uint32_t Tag = 0x31415048u;
struct Owner {
    uint32_t epoch = 0, actor = 0, revision = 0, item = 0, hand = 0, weapon_class = 0, producer = 0;
    bool valid() const {
        return epoch && actor && actor != KJA_ITEM_NONE && revision && item && item != KJA_ITEM_NONE && hand < 2 &&
               weapon_class && producer;
    }
};
inline void clear(kja_heat::Status& s) {
    for (auto& x : s.reserved) x = 0;
}
inline void publish(kja_heat::Status& s, const Owner& o, bool authoritative) {
    clear(s);
    if (!authoritative || !o.valid()) return;
    s.reserved[0] = Tag;
    s.reserved[1] = o.epoch;
    s.reserved[2] = o.actor;
    s.reserved[3] = o.revision;
    s.reserved[4] = o.item;
    s.reserved[5] = o.hand;
    s.reserved[6] = o.weapon_class;
    s.reserved[7] = o.producer;
}
inline bool matches(const kja_heat::Status& s, const Owner& o, uint64_t now, uint64_t frequency) {
    if (!o.valid() || !frequency || s.qpc == 0 || s.qpc > now || now - s.qpc > frequency * 150 / 1000 ||
        s.reserved[0] != Tag)
        return false;
    const uint32_t values[] = {o.epoch, o.actor, o.revision, o.item, o.hand, o.weapon_class, o.producer};
    for (unsigned i = 0; i < 7; ++i)
        if (s.reserved[i + 1] != values[i]) return false;
    return (s.flags_seen & (kja_heat::F_ENABLED | kja_heat::F_FIRE)) == (kja_heat::F_ENABLED | kja_heat::F_FIRE) &&
           s.fam == kja_heat::family_of(o.weapon_class) && s.fam > kja_heat::FamNone && s.fam < kja_heat::FamCount &&
           s.state > kja_heat::S_NONE && s.state <= kja_heat::S_VENTING && s.heat_x100 >= 0 && s.heat_x100 <= 10000 &&
           s.lockout_remaining_ms >= 0;
}
inline bool overheated(const kja_heat::Status& s) {
    return s.state == kja_heat::S_LOCKED || s.state == kja_heat::S_VENTING;
}
static_assert(sizeof(kja_heat::Status) == 448 && offsetof(kja_heat::Status, reserved) == 416 &&
                  sizeof(kja_heat::Shared) == 896,
              "HEAT01 optional identity ABI unchanged");
}
