#pragma once
#include "kja_equipment_v001.h"

namespace kja_retail_blaster {
enum Family { None, Dual, Pistol, Rifle, Heavy };
inline bool equipped(const kja_equipped_weapon& w) {
    return w.object_id && w.object_id != KJA_ITEM_NONE;
}
inline int family(const kja_equipped_weapon& right, const kja_equipped_weapon& left, bool single) {
    if (!equipped(right)) return None;
    if (right.weapon_class == KJA_W_PISTOL && left.weapon_class == KJA_W_PISTOL && equipped(left))
        return right.object_id != left.object_id ? Dual : None;
    if (!single) return None;
    switch (right.weapon_class) {
        case KJA_W_PISTOL: return !equipped(left) && left.weapon_class == KJA_W_NONE ? Pistol : None;
        case KJA_W_RIFLE:
        case KJA_W_SNIPER: return Rifle;
        case KJA_W_REPEATER:
        case KJA_W_HEAVY: return Heavy;
        default: return None;
    }
}
inline bool enabled(unsigned scope, bool ally) {
    return scope == 2 || (scope == 1 && ally);
}
inline const char* clip(int family, bool fire) {
    switch (family) {
        case Dual: return fire ? "b6a1" : "g6r1";
        case Pistol: return fire ? "b5a1" : "g5r1";
        case Rifle: return fire ? "b7a1" : "g7r1";
        case Heavy: return fire ? "b9a1" : "g9r1";
        default: return "";
    }
}
}
